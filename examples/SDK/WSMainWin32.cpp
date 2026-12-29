#include "NimEmbeddedResources.h"
#include "duilib/UIlib.h"
#include "duilib/Platform/Win32/WSHost.h"
#include "WSExample.h"
#include <base/thread/framework_thread.h>
#include <base/thread/thread_manager.h>
#include <ole2.h>

class WSConsumerWindow final : public ui::WindowImplBase
{
  public:
    std::wstring GetSkinFolder() override
    {
        return {};
    }
    std::wstring GetSkinFile() override
    {
        return L"layout.xml";
    }
    std::wstring GetWindowClassName() const override
    {
        return L"WSConsumerWindow";
    }

    void InitWindow() override
    {
        ready_ = example_.Bind(
            [this](const std::wstring& name)
            {
                auto* host = dynamic_cast<WSHost*>(FindControl(name));
                return host ? host->Widget() : nullptr;
            });
    }

    bool Ready() const
    {
        return ready_;
    }

    void OnFinalMessage(HWND handle) override
    {
        ui::Window::OnFinalMessage(handle);
        ::PostQuitMessage(0);
    }

  private:
    WSExample example_;
    bool ready_ = false;
};

class WSConsumerApp final : public nbase::FrameworkThread
{
  public:
    WSConsumerApp() : nbase::FrameworkThread("WSConsumer")
    {
    }

    int RunApp()
    {
        RunOnCurrentThreadWithLoop(nbase::MessageLoop::kUIMessageLoop);
        return result_;
    }

  private:
    void Init() override
    {
        nbase::ThreadManager::RegisterThread(0);
        if (!ui::GlobalManager::OpenEmbeddedResources(
                NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes), NimEmbeddedResources::sha256))
        {
            return ::PostQuitMessage(1);
        }

        ui::GlobalManager::Startup(L"", {}, true);
        started_ = true;
        window_ = std::make_unique<WSConsumerWindow>();
        if (!window_->Create(nullptr, L"NIM SDK", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 0, false) ||
            !window_->GetRoot() || !window_->Ready())
        {
            return ::PostQuitMessage(1);
        }
        window_->CenterWindow();
        ::ShowWindow(window_->GetHWND(), SW_SHOW);
        result_ = 0;
    }

    void Cleanup() override
    {
        window_.reset();
        if (started_)
        {
            ui::GlobalManager::Shutdown();
        }
        SetThreadWasQuitProperly(true);
        nbase::ThreadManager::UnregisterThread();
    }

    int result_ = 1;
    bool started_ = false;
    std::unique_ptr<WSConsumerWindow> window_;
};

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    if (!NimVersion::Compatible() || FAILED(::OleInitialize(nullptr)))
    {
        return 1;
    }
    const int result = WSConsumerApp().RunApp();
    ::OleUninitialize();
    return result;
}
