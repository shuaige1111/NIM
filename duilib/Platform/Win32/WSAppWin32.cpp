#include "StdAfx.h"
#include "WSHost.h"
#include "duilib/Platform/WSAppPlatform.h"
#include "base/thread/framework_thread.h"
#include "base/thread/thread_manager.h"
#include <windowsx.h>
#include <shellapi.h>
#include <stdexcept>
#include <exception>

class WSWinWindow final : public ui::WindowImplBase, public WSNativeWindow
{
  public:
    WSWinWindow(const std::wstring& layout, const std::wstring& title, HWND parent, bool modal)
        : layout_(layout), owner_(modal ? parent : nullptr)
    {
        if (!Create(parent, title.c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 0, false) || !GetRoot())
        {
            if (Alive())
            {
                ::DestroyWindow(GetHWND());
            }
            throw std::runtime_error("Cannot open NIM window layout");
        }
    }
    ~WSWinWindow() override
    {
        if (Alive())
        {
            ::DestroyWindow(GetHWND());
        }
    }
    std::wstring GetSkinFolder() override
    {
        return {};
    }
    std::wstring GetSkinFile() override
    {
        return layout_;
    }
    std::wstring GetWindowClassName() const override
    {
        return L"NIM_WSApplicationWindow";
    }
    void InitWindow() override
    {
    }
    void Show() override
    {
        if (!popup_)
        {
            CenterWindow();
        }
        if (owner_ && ::IsWindowEnabled(owner_))
        {
            ::EnableWindow(owner_, FALSE);
            restore_ = true;
        }
        SetVisible(true);
    }
    void Activate() override
    {
        ::ShowWindow(GetHWND(), ::IsIconic(GetHWND()) ? SW_RESTORE : SW_SHOW);
        ::SetForegroundWindow(GetHWND());
    }
    void SetVisible(bool visible) override
    {
        ::ShowWindow(GetHWND(), visible ? (passive_ ? SW_SHOWNOACTIVATE : SW_SHOW) : SW_HIDE);
    }
    void PlacePopup(int x, int y, bool passive) override
    {
        popup_ = true;
        passive_ = passive;
        const auto hwnd = GetHWND();
        const auto style = ::GetWindowLongPtrW(hwnd, GWL_STYLE);
        ::SetWindowLongPtrW(hwnd, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        auto ex = ::GetWindowLongPtrW(hwnd, GWL_EXSTYLE) | WS_EX_TOOLWINDOW;
        ::SetWindowLongPtrW(hwnd, GWL_EXSTYLE, passive ? ex | WS_EX_NOACTIVATE : ex);
        ::SetWindowPos(hwnd, HWND_TOP, x, y, 0, 0, SWP_FRAMECHANGED | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    void CloseWindow() override
    {
        Close();
    }
    bool Alive() const override
    {
        return !finished_ && ::IsWindow(GetHWND()) != FALSE;
    }
    uintptr_t Handle() const override
    {
        return reinterpret_cast<uintptr_t>(GetHWND());
    }
    NimRect ClientPixels() const override
    {
        RECT area{};
        POINT origin{};
        ::GetClientRect(GetHWND(), &area);
        ::ClientToScreen(GetHWND(), &origin);
        return {origin.x, origin.y, area.right, area.bottom};
    }
    WSScreen Screen() const override
    {
        auto monitor = ::MonitorFromWindow(GetHWND(), MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{sizeof(MONITORINFO)};
        ::GetMonitorInfoW(monitor, &info);
        auto r = info.rcMonitor;
        return {{r.left, r.top, r.right - r.left, r.bottom - r.top},
                ui::DpiManager::GetMonitorDPI(monitor) / 96.};
    }
    std::shared_ptr<WSWidget> Lookup(const std::wstring& name) override
    {
        auto* host = dynamic_cast<WSHost*>(FindControl(name));
        return host ? host->Widget() : nullptr;
    }
    bool FocusWidget(const std::wstring& name) override
    {
        auto* target = FindControl(name);
        if (!target || !target->IsEnabled() || !target->IsVisible())
        {
            return false;
        }
        target->SetFocus();
        return true;
    }
    LRESULT OnNcHitTest(UINT msg, WPARAM w, LPARAM l, BOOL& handled) override
    {
        auto hit = ui::WindowImplBase::OnNcHitTest(msg, w, l, handled);
        if (hit == HTCAPTION && GetRoot())
        {
            POINT point{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            ::ScreenToClient(GetHWND(), &point);
            if (auto* host = dynamic_cast<WSHost*>(FindControl(point)); host && host->Widget()->TabStop())
            {
                return HTCLIENT;
            }
        }
        return hit;
    }
    LRESULT OnKillFocus(UINT msg, WPARAM w, LPARAM l, BOOL& handled) override
    {
        if (popup_ && !passive_)
        {
            Close();
        }
        return ui::WindowImplBase::OnKillFocus(msg, w, l, handled);
    }
    void OnFinalMessage(HWND hwnd) override
    {
        finished_ = true;
        ui::Window::OnFinalMessage(hwnd);
        if (restore_ && ::IsWindow(owner_))
        {
            ::EnableWindow(owner_, TRUE);
            ::SetActiveWindow(owner_);
        }
        restore_ = false;
        if (closed)
        {
            closed();
        }
    }

  private:
    std::wstring layout_;
    HWND owner_ = nullptr;
    bool restore_ = false, finished_ = false;
    bool popup_ = false, passive_ = false;
};

class WSWinApplication final : public WSAppPlatform, private nbase::FrameworkThread
{
  public:
    WSWinApplication() : nbase::FrameworkThread("NIM UI")
    {
    }
    void Run(const WSResourceManager& resources, std::function<void()> start,
             std::function<void()> finish) override
    {
        resources_ = &resources;
        start_ = std::move(start);
        finish_ = std::move(finish);
        if (FAILED(::OleInitialize(nullptr)))
        {
            throw std::runtime_error("NIM requires an STA UI thread");
        }
        try
        {
            RunOnCurrentThreadWithLoop(nbase::MessageLoop::kUIMessageLoop);
        }
        catch (...)
        {
            ::OleUninitialize();
            throw;
        }
        ::OleUninitialize();
        if (error_)
        {
            std::rethrow_exception(error_);
        }
    }
    bool Schedule(std::chrono::milliseconds delay, WSDispatcher::Task work) override
    {
        return delay.count() == 0 ? nbase::ThreadManager::PostTask(0, work)
                                  : nbase::ThreadManager::PostDelayedTask(
                                        0, work, nbase::TimeDelta::FromMilliseconds(delay.count()));
    }
    std::vector<unsigned char> ReadResource(const std::wstring& path) const override
    {
        std::vector<unsigned char> bytes;
        ui::GlobalManager::ReadZipEntry(path, bytes, 64 * 1024 * 1024);
        return bytes;
    }
    void Stop() override
    {
        ::PostQuitMessage(0);
    }
    std::unique_ptr<WSNativeWindow> MakeWindow(const std::wstring& layout, const std::wstring& title,
                                               WSNativeWindow* owner, bool modal) override
    {
        return std::make_unique<WSWinWindow>(layout, title,
                                             owner ? reinterpret_cast<HWND>(owner->Handle()) : nullptr, modal);
    }

  private:
    void Init() override
    {
        try
        {
            registered_ = nbase::ThreadManager::RegisterThread(0);
            if (!registered_ || !ui::GlobalManager::OpenEmbeddedResources(
                                    resources_->Data(), resources_->Size(), resources_->Digest()))
            {
                throw std::runtime_error("NIM UI thread or resource initialization failed");
            }
            ui::GlobalManager::Startup(L"", {}, true);
            started_ = true;
            start_();
        }
        catch (...)
        {
            error_ = std::current_exception();
            ::PostQuitMessage(1);
        }
    }
    void Cleanup() override
    {
        finish_();
        if (started_)
        {
            ui::GlobalManager::Shutdown();
        }
        SetThreadWasQuitProperly(true);
        if (registered_)
        {
            nbase::ThreadManager::UnregisterThread();
        }
    }
    bool started_ = false, registered_ = false;
    std::exception_ptr error_;
    std::function<void()> start_, finish_;
    const WSResourceManager* resources_ = nullptr;
};

std::unique_ptr<WSAppPlatform> WSAppPlatform::Create()
{
    return std::make_unique<WSWinApplication>();
}

std::vector<std::wstring> WSApplication::Arguments(int, char**)
{
    int count = 0;
    auto args = ::CommandLineToArgvW(::GetCommandLineW(), &count);
    if (!args)
    {
        return {};
    }
    std::vector<std::wstring> result(args, args + count);
    ::LocalFree(args);
    return result;
}
