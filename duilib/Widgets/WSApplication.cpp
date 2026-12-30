#include "WSApplication.h"
#include "duilib/Platform/WSAppPlatform.h"
#include "core/NimVersion.h"
#include "core/NimLog.h"
#include <atomic>
#include <mutex>
#include <thread>
#include <stdexcept>

int WSScreen::Logical(int pixel) const
{
    return int(std::floor((pixel + 0.5) / (scale > 0 ? scale : 1.)));
}

int WSScreen::Pixel(int logical) const
{
    return int(std::round(logical * (scale > 0 ? scale : 1.)));
}

NimRect WSScreen::ToPixels(NimRect r) const
{
    return {Pixel(r.x), Pixel(r.y), Pixel(r.Right()) - Pixel(r.x), Pixel(r.Bottom()) - Pixel(r.y)};
}

class WSResourceManager::Impl
{
  public:
    std::vector<unsigned char> bytes;
    std::array<unsigned char, 32> digest{};
};

WSResourceManager::WSResourceManager() : impl_(std::make_unique<Impl>())
{
}

WSResourceManager::~WSResourceManager() = default;

bool WSResourceManager::Load(const unsigned char* data, size_t size,
                             const std::array<unsigned char, 32>& digest)
{
    if (!data || !size)
    {
        return false;
    }
    std::vector<unsigned char> copy(data, data + size);
    impl_->bytes.swap(copy);
    impl_->digest = digest;
    return true;
}

const unsigned char* WSResourceManager::Data() const
{
    return impl_->bytes.data();
}

size_t WSResourceManager::Size() const
{
    return impl_->bytes.size();
}

const std::array<unsigned char, 32>& WSResourceManager::Digest() const
{
    return impl_->digest;
}

class WSDispatcher::Impl
{
  public:
    std::mutex mutex;
    WSAppPlatform* host = nullptr;
    const std::thread::id owner = std::this_thread::get_id();
};

bool WSDispatcher::Post(Task task) const
{
    return After(std::chrono::milliseconds(0), std::move(task));
}

// 关闭时先断开投递入口，后台线程保留的调度器副本随后只返回失败。
bool WSDispatcher::After(std::chrono::milliseconds delay, Task task) const
{
    if (!impl_ || !task || delay.count() < 0 || delay.count() > 2147483647)
    {
        return false;
    }
    std::lock_guard<std::mutex> guard(impl_->mutex);
    if (!impl_->host)
    {
        return false;
    }
    return impl_->host->Schedule(delay,
                                 [weak = std::weak_ptr<Impl>(impl_), task = std::move(task)]
                                 {
                                     auto context = weak.lock();
                                     if (!context || !context->host)
                                     {
                                         return;
                                     }
                                     try
                                     {
                                         task();
                                     }
                                     catch (...)
                                     {
                                         NimLog::Error("ui.task.exception");
                                     }
                                 });
}

bool WSDispatcher::IsUiThread() const
{
    if (!impl_ || impl_->owner != std::this_thread::get_id())
    {
        return false;
    }
    std::lock_guard<std::mutex> guard(impl_->mutex);
    return impl_->host != nullptr;
}

class WSRepeatTask final : public std::enable_shared_from_this<WSRepeatTask>
{
  public:
    WSDispatcher queue;
    std::chrono::milliseconds delay{};
    WSDispatcher::Task callback;
    std::atomic<bool> active{true};
    bool Schedule()
    {
        return queue.After(delay,
                           [weak = weak_from_this()]
                           {
                               if (auto timer = weak.lock(); timer && timer->active)
                               {
                                   timer->callback();
                                   if (timer->active)
                                   {
                                       timer->Schedule();
                                   }
                               }
                           });
    }
};

WSConnection WSDispatcher::Repeat(std::chrono::milliseconds interval, Task task) const
{
    if (interval.count() < 1 || !task)
    {
        return {};
    }
    auto timer = std::make_shared<WSRepeatTask>();
    timer->queue = *this;
    timer->delay = interval;
    timer->callback = std::move(task);
    if (!timer->Schedule())
    {
        return {};
    }
    return WSConnection(
        [timer]
        {
            timer->active = false;
        });
}

bool WSTimer::Start(const WSDispatcher& dispatcher, std::chrono::milliseconds interval, WSDispatcher::Task task)
{
    timer_ = dispatcher.Repeat(interval, std::move(task));
    return timer_.Connected();
}

void WSTimer::Stop()
{
    timer_.Disconnect();
}

class WSWindow::Impl
{
  public:
    std::wstring layout, title;
    WSWindow* owner = nullptr;
    WSDispatcher dispatcher;
    std::unique_ptr<WSNativeWindow> native;
    std::function<bool(WSWindow&, WSNativeWindow*, bool, const Ready&)> open;
    std::weak_ptr<Impl> parent;
    std::vector<std::shared_ptr<WSWindow>> children;
    static std::map<uintptr_t, WSWindow*>& Windows()
    {
        thread_local std::map<uintptr_t, WSWindow*> windows;
        return windows;
    }
    uintptr_t registered = 0;
    std::vector<std::function<void()>> closing;
    void Release()
    {
        open = {};
        if (registered)
        {
            auto it = Windows().find(registered);
            if (it != Windows().end() && it->second == owner)
            {
                Windows().erase(it);
            }
            registered = 0;
        }
        if (native)
        {
            native->closed = {};
        }
        for (auto& child : children)
        {
            child->impl_->Release();
        }
        children.clear();
        native.reset();
        auto callbacks = std::move(closing);
        closing.clear();
        for (auto& callback : callbacks)
        {
            try
            {
                callback();
            }
            catch (...)
            {
                NimLog::Error("ui.window.close.callback");
            }
        }
        // 关闭后保留调度器副本，已排队任务由弱引用和窗口存活状态过滤。
    }
};

WSWindow::WSWindow(std::wstring title) : impl_(std::make_shared<Impl>())
{
    impl_->owner = this;
    impl_->title = std::move(title);
}

WSWindow::~WSWindow()
{
    impl_->Release();
    impl_->owner = nullptr;
}

bool WSWindow::Load(const std::wstring& layout)
{
    if (impl_->native || layout.empty())
    {
        return false;
    }
    impl_->layout = layout;
    return true;
}

bool WSWindow::IsOpen() const
{
    return impl_->native && impl_->native->Alive();
}

std::shared_ptr<WSWidget> WSWindow::Find(const std::wstring& name) const
{
    return IsOpen() ? impl_->native->Lookup(name) : nullptr;
}

bool WSWindow::Focus(const std::wstring& name)
{
    return IsOpen() && impl_->native->FocusWidget(name);
}

WSScreen WSWindow::Screen() const
{
    return IsOpen() ? impl_->native->Screen() : WSScreen{};
}

NimRect WSWindow::ClientPixels() const
{
    return IsOpen() ? impl_->native->ClientPixels() : NimRect{};
}

uintptr_t WSWindow::Handle() const
{
    return IsOpen() ? impl_->native->Handle() : 0;
}

void WSWindow::OnClosed(std::function<void()> callback)
{
    if (callback && IsOpen())
    {
        impl_->closing.push_back(std::move(callback));
    }
}

WSWindow* WSWindow::FromHandle(uintptr_t handle)
{
    auto& windows = Impl::Windows();
    auto it = windows.find(handle);
    return it != windows.end() && it->second->IsOpen() ? it->second : nullptr;
}

void WSWindow::Activate()
{
    if (IsOpen())
    {
        impl_->native->Activate();
    }
}

void WSWindow::SetVisible(bool visible)
{
    if (IsOpen())
    {
        impl_->native->SetVisible(visible);
    }
}

void WSWindow::PlacePopup(int x, int y, bool passive)
{
    if (IsOpen())
    {
        impl_->native->PlacePopup(x, y, passive);
    }
}

void WSWindow::Close()
{
    if (IsOpen())
    {
        impl_->native->CloseWindow();
    }
}

WSDispatcher WSWindow::Dispatcher() const
{
    return impl_->dispatcher;
}

bool WSWindow::Post(Ready task)
{
    if (!task)
    {
        return false;
    }
    return impl_->dispatcher.Post(
        [weak = std::weak_ptr<Impl>(impl_), task = std::move(task)]
        {
            if (auto state = weak.lock(); state && state->owner && state->owner->IsOpen())
            {
                task(*state->owner);
            }
        });
}

std::shared_ptr<WSWindow> WSWindow::Open(const std::wstring& layout, const std::wstring& title, Ready ready,
                                         bool modal)
{
    if (!IsOpen() || !impl_->dispatcher.IsUiThread() || !impl_->open)
    {
        return {};
    }
    auto child = std::make_shared<WSWindow>(title);
    child->impl_->parent = impl_;
    if (!child->Load(layout) || !impl_->open(*child, impl_->native.get(), modal, ready))
    {
        return {};
    }
    impl_->children.push_back(child);
    return child;
}

class WSApplication::Impl
{
  public:
    WSResourceManager resources;
    WSDispatcher queue;
    std::unique_ptr<WSAppPlatform> platform;
    std::string error;
    int result = 0;
    bool running = false;

    // 用同一条路径初始化主窗口和子窗口，用户回调执行时 XML 已完整加载。
    bool Open(WSWindow& window, WSNativeWindow* parent, bool modal, const WSWindow::Ready& ready)
    {
        auto state = window.impl_;
        try
        {
            state->dispatcher = queue;
            state->native = platform->MakeWindow(state->layout, state->title, parent, modal);
            if (!state->native || !state->native->Alive())
            {
                throw std::runtime_error("Could not create NIM window");
            }
            state->registered = window.Handle();
            WSWindow::Impl::Windows()[state->registered] = &window;
            state->open = [this](auto& child, auto* owner, bool blocked, const auto& init)
            {
                return Open(child, owner, blocked, init);
            };
            state->native->closed =
                [this, weak = std::weak_ptr<WSWindow::Impl>(state), main = parent == nullptr]
            {
                if (main)
                {
                    platform->Stop();
                    return;
                }
                // 延迟释放，避免在窗口消息回调栈内删除当前对象。
                queue.Post(
                    [weak]
                    {
                        auto child = weak.lock();
                        auto host = child ? child->parent.lock() : nullptr;
                        if (host)
                        {
                            child->Release();
                            auto& list = host->children;
                            list.erase(std::remove_if(list.begin(), list.end(),
                                                      [&](const auto& item)
                                                      {
                                                          return item->impl_ == child;
                                                      }),
                                       list.end());
                        }
                    });
            };
            if (ready)
            {
                ready(window);
            }
            if (window.IsOpen())
            {
                state->native->Show();
            }
            return true;
        }
        catch (const std::exception& ex)
        {
            error = ex.what();
        }
        catch (...)
        {
            error = "NIM window initialization failed";
        }
        state->Release();
        return false;
    }
};

WSApplication::WSApplication() : impl_(std::make_unique<Impl>())
{
}

WSApplication::~WSApplication() = default;

// 默认参数来自应用头文件，随后检查各动态库的构建信息。
const char* WSApplication::IncompatibleModule(unsigned abi, unsigned minor) noexcept
{
    if (!NimVersion::Compatible(abi, minor))
    {
        return "NimCore";
    }
    if (!NimVersion::Matches(NimBaseBuild::Info()))
    {
        return "NimBase";
    }
    if (!NimVersion::Matches(NimDuiBuild::Info()))
    {
        return "NimDui";
    }
#ifdef NIM_WITH_SKIA
    if (!NimVersion::Matches(NimSkiaBuild::Info()))
    {
        return "NimSkia";
    }
#endif
    return nullptr;
}

bool WSApplication::Initialize(const unsigned char* bytes, size_t size,
                               const std::array<unsigned char, 32>& digest, unsigned abi, unsigned minor)
{
    if (impl_->running)
    {
        impl_->error = "The application is already running";
        return false;
    }
    if (auto module = IncompatibleModule(abi, minor))
    {
        impl_->error = std::string("Incompatible NIM module: ") + module;
        return false;
    }
    if (!impl_->resources.Load(bytes, size, digest))
    {
        impl_->error = "Missing embedded resources";
        return false;
    }
    impl_->error.clear();
    return true;
}

WSDispatcher WSApplication::Dispatcher() const
{
    return impl_->queue;
}

std::string WSApplication::LastError() const
{
    return impl_->error;
}

std::vector<unsigned char> WSApplication::ReadResource(const std::wstring& path) const
{
    if (!impl_->queue.IsUiThread() || path.empty() || path.find(L'\0') != std::wstring::npos)
    {
        return {};
    }
    auto key = path;
    std::replace(key.begin(), key.end(), L'\\', L'/');
    if (key.front() == L'/' || key.find(L':') != std::wstring::npos ||
        (L"/" + key + L"/").find(L"/../") != std::wstring::npos)
    {
        return {};
    }
    return impl_->platform->ReadResource(key);
}

void WSApplication::Quit(int result)
{
    if (!impl_->queue.IsUiThread())
    {
        impl_->queue.Post(
            [this, result]
            {
                Quit(result);
            });
        return;
    }
    impl_->result = result;
    impl_->platform->Stop();
}

int WSApplication::Run(WSWindow& window, WSWindow::Ready ready)
{
    auto& app = *impl_;
    if (app.running || window.impl_->layout.empty() || window.impl_->native || !app.resources.Size())
    {
        app.error = "Initialize resources and specify a main window layout before Run";
        return 1;
    }
    app.running = true;
    app.error.clear();
    app.result = 0;
    app.queue.impl_ = std::make_shared<WSDispatcher::Impl>();
    auto finish = [&]
    {
        {
            std::lock_guard<std::mutex> guard(app.queue.impl_->mutex);
            app.queue.impl_->host = nullptr;
        }
        window.impl_->Release();
    };
    try
    {
        app.platform = WSAppPlatform::Create();
        app.platform->Run(
            app.resources,
            [&]
            {
                {
                    std::lock_guard<std::mutex> guard(app.queue.impl_->mutex);
                    app.queue.impl_->host = app.platform.get();
                }
                if (!app.Open(window, nullptr, false, ready))
                {
                    app.result = 1;
                    app.platform->Stop();
                }
            },
            finish);
    }
    catch (const std::exception& e)
    {
        app.error = e.what();
        app.result = 1;
    }
    catch (...)
    {
        app.error = "NIM event loop failed";
        app.result = 1;
    }
    finish();
    app.platform.reset();
    app.running = false;
    return app.result;
}
