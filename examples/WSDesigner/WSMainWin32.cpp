#include "NimEmbeddedResources.h"
#include "duilib/UIlib.h"
#include "duilib/Platform/Win32/WSHost.h"
#include "WSDesigner.h"
#include <base/thread/framework_thread.h>
#include <base/thread/thread_manager.h>
#include <ole2.h>
#include <shellapi.h>

class WSDesignerWindow final : public ui::WindowImplBase
{
  public:
    std::wstring GetSkinFolder() override
    {
        return {};
    }
    std::wstring GetSkinFile() override
    {
        return L"designer.xml";
    }
    std::wstring GetWindowClassName() const override
    {
        return L"WSDesignerWindow";
    }

    void InitWindow() override
    {
        samples_.focus = [this](const std::wstring& name)
        {
            if (auto* target = FindControl(name))
            {
                target->SetFocus();
            }
        };
        samples_.Bind(
            [this](const std::wstring& name)
            {
                auto* host = dynamic_cast<WSHost*>(FindControl(name));
                return host ? host->Widget() : nullptr;
            });
    }

    WSDesigner samples_;

    void OnFinalMessage(HWND handle) override
    {
        ui::Window::OnFinalMessage(handle);
        ::PostQuitMessage(0);
    }
};

class WSDesignerApp final : public nbase::FrameworkThread
{
  public:
    WSDesignerApp() : nbase::FrameworkThread("WSDesigner")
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
        window_ = std::make_unique<WSDesignerWindow>();
        if (!window_->Create(nullptr, L"NIM UI · WSDesigner", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 0,
                             false) ||
            !window_->GetRoot())
        {
            return ::PostQuitMessage(1);
        }
        int count = 0;
        auto args = ::CommandLineToArgvW(::GetCommandLineW(), &count);
        if (args)
        {
            if (count == 2)
            {
                window_->samples_.OpenFile(args[1]);
            }
            ::LocalFree(args);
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
    std::unique_ptr<WSDesignerWindow> window_;
};

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    if (FAILED(::OleInitialize(nullptr)))
    {
        return 1;
    }
    const int result = WSDesignerApp().RunApp();
    ::OleUninitialize();
    return result;
}
