#include "duilib/Platform/WSAppPlatform.h"
#include "X11Window.h"
#include <clocale>
#include <stdexcept>

class WSLinuxApplication final : public WSAppPlatform
{
  public:
    std::unique_ptr<NimDispatcher> loop = NimDesktop::NewDispatcher();
    NimResources assets;
    std::unique_ptr<NimDocument> document;
    std::vector<NimX11Window*> windows;

    void Run(const WSResourceManager& resources, std::function<void()> start,
             std::function<void()> finish) override
    {
        std::setlocale(LC_CTYPE, "");
        WSRenderer::Start();
        assets.Load(resources.Data(), resources.Size(), resources.Digest().data());
        document = std::make_unique<NimDocument>(assets);
        // 一次轮询覆盖所有顶层窗口，回调中打开新窗口不会改变正在遍历的列表。
        loop->SetFrame(
            [this]
            {
                const auto active = windows;
                bool pending = false;
                for (auto* window : active)
                {
                    if (std::find(windows.begin(), windows.end(), window) != windows.end())
                    {
                        pending = window->Service() || pending;
                    }
                }
                return pending;
            });
        start();
        try
        {
            loop->Run();
        }
        catch (...)
        {
            finish();
            throw;
        }
        finish();
    }
    bool Schedule(std::chrono::milliseconds delay, WSDispatcher::Task work) override
    {
        if (delay.count() == 0)
        {
            loop->Post(std::move(work));
        }
        else
        {
            loop->After(delay, std::move(work));
        }
        return true;
    }
    std::vector<unsigned char> ReadResource(const std::wstring& path) const override
    {
        return assets.Read(NimResources::Utf8(path));
    }
    void Stop() override
    {
        loop->Stop();
    }
    std::unique_ptr<WSNativeWindow> MakeWindow(const std::wstring& layout, const std::wstring& title,
                                               WSNativeWindow* owner, bool modal) override;
};

class WSLinuxWindow final : public WSNativeWindow
{
  public:
    WSLinuxWindow(WSLinuxApplication& app, const std::wstring& layout, const std::wstring& title,
                  WSLinuxWindow* owner, bool modal)
        : app_(app), scene_(*app.document), window_(*app.loop, scene_), owner_(modal ? owner : nullptr)
    {
        scene_.root = app.document->Load(NimResources::Utf8(layout));
        scene_.nativeFrame = scene_.root->Get("nativeframe") != "false";
        if (scene_.nativeFrame)
        {
            for (auto name : {L"minbtn", L"maxbtn", L"restorebtn", L"closebtn", L"titlebar"})
            {
                if (auto node = scene_.Find(name))
                {
                    node->visible = false;
                }
            }
        }
        window_.Create(title, owner ? owner->Handle() : 0, modal);
        window_.onClosed = [this]
        {
            if (closed)
            {
                closed();
            }
        };
        app_.windows.push_back(&window_);
        if (owner_)
        {
            owner_->window_.Block(true);
        }
    }
    ~WSLinuxWindow() override
    {
        if (owner_)
        {
            owner_->window_.Block(false);
        }
        auto& list = app_.windows;
        list.erase(std::remove(list.begin(), list.end(), &window_), list.end());
    }
    void Show() override
    {
        window_.Map();
    }
    void Activate() override
    {
        window_.Activate();
    }
    void SetVisible(bool visible) override
    {
        window_.SetVisible(visible);
    }
    void PlacePopup(int x, int y, bool passive) override
    {
        window_.PlacePopup(x, y, passive);
    }
    void CloseWindow() override
    {
        window_.RequestClose();
    }
    bool Alive() const override
    {
        return window_.Alive();
    }
    uintptr_t Handle() const override
    {
        return window_.Handle();
    }
    NimRect ClientPixels() const override
    {
        return window_.ClientPixels();
    }
    WSScreen Screen() const override
    {
        return window_.Screen();
    }
    std::shared_ptr<WSWidget> Lookup(const std::wstring& name) override
    {
        auto* item = scene_.Find(name);
        return item ? item->widget : nullptr;
    }
    bool FocusWidget(const std::wstring& name) override
    {
        auto* item = scene_.Find(name);
        if (!item || !item->visible || !item->enabled)
        {
            return false;
        }
        scene_.Focus(item);
        return true;
    }

  private:
    WSLinuxApplication& app_;
    NimScene scene_;
    NimX11Window window_;
    WSLinuxWindow* owner_;
};

std::unique_ptr<WSNativeWindow> WSLinuxApplication::MakeWindow(const std::wstring& layout,
                                                               const std::wstring& title, WSNativeWindow* owner,
                                                               bool modal)
{
    return std::make_unique<WSLinuxWindow>(*this, layout, title, static_cast<WSLinuxWindow*>(owner), modal);
}

std::unique_ptr<WSAppPlatform> WSAppPlatform::Create()
{
    return std::make_unique<WSLinuxApplication>();
}

std::vector<std::wstring> WSApplication::Arguments(int argc, char** argv)
{
    std::vector<std::wstring> result;
    for (int i = 0; i < argc; ++i)
    {
        result.push_back(NimResources::Wide(argv[i]));
    }
    return result;
}
