#pragma once
#include "WSBrowser.h"
#include "include/cef_api_hash.h"
#include "include/capi/cef_app_capi.h"
#include "include/capi/cef_client_capi.h"
#include "include/capi/cef_parser_capi.h"
#include <atomic>
#include <cstring>
#include <mutex>
#include <thread>
#include <utility>

// CEF 交给调用者的引用由当前作用域负责释放。交给其他 CEF 函数时显式转移所有权。
template <class T> class WSCefRef final
{
  public:
    explicit WSCefRef(T* value = nullptr) : ptr_(value)
    {
    }
    WSCefRef(const WSCefRef&) = delete;
    WSCefRef& operator=(const WSCefRef&) = delete;
    WSCefRef(WSCefRef&& other) noexcept : ptr_(other.Take())
    {
    }
    ~WSCefRef()
    {
        Reset();
    }
    void Reset(T* value = nullptr)
    {
        auto old = std::exchange(ptr_, value);
        if (old)
        {
            old->base.release(&old->base);
        }
    }
    T* Take()
    {
        return std::exchange(ptr_, nullptr);
    }
    T* operator->() const
    {
        return ptr_;
    }
    operator T*() const
    {
        return ptr_;
    }

  private:
    T* ptr_;
};

// 每张回调表都有单独的引用计数，使用弱引用避免浏览器与宿主互相持有。
template <class T> class WSCefHandler final : public T
{
  public:
    explicit WSCefHandler(std::weak_ptr<WSBrowserState> owner = {}) : T{}, state(std::move(owner))
    {
        this->base.size = sizeof(T);
        this->base.add_ref = Add;
        this->base.release = Release;
        this->base.has_one_ref = One;
        this->base.has_at_least_one_ref = Alive;
    }
    static std::shared_ptr<WSBrowserState> Owner(T* self)
    {
        return static_cast<WSCefHandler*>(self)->state.lock();
    }

  private:
    std::atomic<int> refs{1};
    std::weak_ptr<WSBrowserState> state;
    static WSCefHandler* Object(cef_base_ref_counted_t* base)
    {
        return static_cast<WSCefHandler*>(reinterpret_cast<T*>(base));
    }
    static void CEF_CALLBACK Add(cef_base_ref_counted_t* base)
    {
        ++Object(base)->refs;
    }
    static int CEF_CALLBACK Release(cef_base_ref_counted_t* base)
    {
        auto self = Object(base);
        if (--self->refs == 0)
        {
            delete self;
            return 1;
        }
        return 0;
    }
    static int CEF_CALLBACK One(cef_base_ref_counted_t* base)
    {
        return Object(base)->refs == 1;
    }
    static int CEF_CALLBACK Alive(cef_base_ref_counted_t* base)
    {
        return Object(base)->refs > 0;
    }
};

class WSCefText final
{
  public:
    static std::wstring Read(const cef_string_t* text)
    {
        return text ? CefString(text).ToWString() : std::wstring{};
    }
    static std::wstring Take(cef_string_userfree_t value)
    {
        CefString text;
        text.AttachToUserFree(value);
        return text.ToWString();
    }
};

class WSCefLoop final
{
  public:
    bool running = false;
    bool closing = false;
    bool pumping = false;
    bool initialized = false;
    std::mutex scheduling;
    uint64_t wakeup = 0;
    bool attached = false, immediate = false;
    void Schedule(int64_t delay);
    WSConnection timer;
    WSDispatcher queue;
    std::map<int, std::shared_ptr<WSBrowserState>> browsers;
    static WSCefLoop& Current();
    static cef_app_t* App();
    void Pump();
    void Attach(const WSDispatcher& dispatcher);
    void Stop();
};

class WSBrowserState final : public std::enable_shared_from_this<WSBrowserState>
{
  public:
    std::weak_ptr<WSBrowser> widget;
    WSCefRef<cef_browser_t> browser;
    WSCefRef<cef_browser_host_t> host;
    std::wstring url = L"about:blank", localUrl, origin;
    std::function<void(const std::wstring&)> message;
    bool loading = false, back = false, forward = false, native = false, pending = false, closed = false;
    bool focus = false, left = false, right = false;
    int width = 0, height = 0, popupWidth = 0, popupHeight = 0;
    int id = 0;
    double zoom = 1, scale = 1;
    NimRect area{}, popup{};
    uintptr_t owner = 0;
    std::vector<uint32_t> pixels, popupPixels;
    WSDispatcher dispatcher;
    void Prepare(const std::shared_ptr<WSBrowser>& control);
    void Create();
    void Close();
    void Changed(const std::wstring& action, const std::wstring& value = {}, int index = -1);
    void Repaint();
    void Position(NimRect bounds, double dpi);
    void NativeBounds(bool visible);
    void Focus(bool value);
    void Navigate(const std::wstring& target);
    void Render(NimCanvas& canvas);
    bool Input(const WSInput& input);
    bool Allows(const std::wstring& source) const;
    void SetCaret(NimRect caret);
    void Script(const std::wstring& script);
    cef_client_t* Client();
    static cef_render_handler_t* CEF_CALLBACK Renderer(cef_client_t* client);
};
