#include "NimEmbeddedResources.h"
#include "duilib/UIlib.h"
#include "duilib/Platform/Win32/WSHost.h"
#include "WSGalleryData.h"
#include <base/thread/framework_thread.h>
#include <base/thread/thread_manager.h>
#include <ole2.h>
#include <windowsx.h>

class WSGalleryWindow final : public ui::WindowImplBase
{
  public:
    std::wstring GetSkinFolder() override
    {
        return {};
    }
    std::wstring GetSkinFile() override
    {
        return L"gallery.xml";
    }
    std::wstring GetWindowClassName() const override
    {
        return L"WSGalleryWindow";
    }

    // 按分段控件实际占用的像素保留点击区域，避免缩放或最大化后被当成标题栏拖动。
    LRESULT OnNcHitTest(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled) override
    {
        const auto hit = ui::WindowImplBase::OnNcHitTest(message, wParam, lParam, handled);
        if (hit != HTCAPTION || !GetRoot())
        {
            return hit;
        }
        auto* selector = FindControl(L"renderer");
        if (!selector || !selector->IsVisible())
        {
            return hit;
        }
        POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ::ScreenToClient(GetHWND(), &point);
        const auto bounds = selector->GetPos();
        return ::PtInRect(&bounds, point) ? HTCLIENT : hit;
    }

    void InitWindow() override
    {
        samples_.Bind(
            [this](const std::wstring& name)
            {
                auto* host = dynamic_cast<WSHost*>(FindControl(name));
                return host ? host->Widget() : nullptr;
            });
    }

    WSGalleryData samples_;

    void OnFinalMessage(HWND handle) override
    {
        ui::Window::OnFinalMessage(handle);
        ::PostQuitMessage(0);
    }
};

class WSGalleryApp final : public nbase::FrameworkThread
{
  public:
    WSGalleryApp() : nbase::FrameworkThread("WSGallery")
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
        window_ = std::make_unique<WSGalleryWindow>();
        if (!window_->Create(nullptr, L"NIM UI · WSGallery", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 0, false) ||
            !window_->GetRoot())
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
    std::unique_ptr<WSGalleryWindow> window_;
};

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    if (FAILED(::OleInitialize(nullptr)))
    {
        return 1;
    }
    const int result = WSGalleryApp().RunApp();
    ::OleUninitialize();
    return result;
}
