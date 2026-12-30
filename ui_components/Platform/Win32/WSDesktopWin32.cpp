#include "ui_components/WSDesktopPlatform.h"
#include "ui_components/Menu/WSMenuReader.h"
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <xmllite.h>
#include <wrl/client.h>

bool WSShadow::Apply(WSWindow& window, bool enabled, int radius)
{
    HWND hwnd = reinterpret_cast<HWND>(window.Handle());
    if (!hwnd)
    {
        return false;
    }
    const int border = enabled ? 1 : 0;
    const MARGINS margins{border, border, border, border};
    const DWORD corner = !enabled || radius <= 0 ? 1 : radius <= 5 ? 3 : 2;
    // 旧版系统不支持圆角属性，仍可使用合成器的窗口阴影。
    ::DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner));
    return SUCCEEDED(::DwmExtendFrameIntoClientArea(hwnd, &margins));
}

bool WSMenuReader::Parse(const std::wstring& xml)
{
    using Microsoft::WRL::ComPtr;
    std::wstring data = L"\uFEFF" + xml;
    ComPtr<IStream> stream;
    stream.Attach(
        ::SHCreateMemStream(reinterpret_cast<const BYTE*>(data.data()), UINT(data.size() * sizeof(wchar_t))));
    ComPtr<IXmlReader> reader;
    if (!stream ||
        FAILED(
            CreateXmlReader(__uuidof(IXmlReader), reinterpret_cast<void**>(reader.GetAddressOf()), nullptr)) ||
        FAILED(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit)) ||
        FAILED(reader->SetInput(stream.Get())))
    {
        return false;
    }
    XmlNodeType type;
    HRESULT status;
    while ((status = reader->Read(&type)) == S_OK)
    {
        if (type == XmlNodeType_Element)
        {
            const wchar_t* key = nullptr;
            const wchar_t* value = nullptr;
            if (FAILED(reader->GetLocalName(&key, nullptr)))
            {
                return false;
            }
            std::wstring name(key);
            bool empty = reader->IsEmptyElement() != FALSE;
            Attributes attributes;
            while (reader->MoveToNextAttribute() == S_OK)
            {
                if (FAILED(reader->GetLocalName(&key, nullptr)) || FAILED(reader->GetValue(&value, nullptr)))
                {
                    return false;
                }
                attributes[key] = value;
            }
            reader->MoveToElement();
            if (!Begin(name, std::move(attributes)) || (empty && !End()))
            {
                return false;
            }
        }
        else if (type == XmlNodeType_EndElement && !End())
        {
            return false;
        }
    }
    return status == S_FALSE;
}

class WSWindowsTray final
{
  public:
    static NOTIFYICONDATAW Icon(HWND hwnd, UINT id)
    {
        NOTIFYICONDATAW info{};
        info.cbSize = sizeof(info);
        info.hWnd = hwnd;
        info.uID = id;
        info.uFlags = NIF_ICON;
        info.hIcon = reinterpret_cast<HICON>(::SendMessageW(hwnd, WM_GETICON, ICON_SMALL, 0));
        if (!info.hIcon)
        {
            info.hIcon = ::LoadIconW(nullptr, IDI_APPLICATION);
        }
        return info;
    }
    static UINT Next()
    {
        static thread_local UINT id = 100;
        return ++id;
    }
};

bool WSDesktopPlatform::Notify(WSWindow& window, const std::wstring& title, const std::wstring& text,
                               WSMessageKind kind)
{
    auto info = WSWindowsTray::Icon(reinterpret_cast<HWND>(window.Handle()), WSWindowsTray::Next());
    if (!::Shell_NotifyIconW(NIM_ADD, &info))
    {
        return false;
    }
    info.uFlags = NIF_INFO;
    info.dwInfoFlags = kind == WSMessageKind::Error     ? NIIF_ERROR
                       : kind == WSMessageKind::Warning ? NIIF_WARNING
                                                        : NIIF_INFO;
    wcsncpy_s(info.szInfoTitle, title.c_str(), _TRUNCATE);
    wcsncpy_s(info.szInfo, text.c_str(), _TRUNCATE);
    bool sent = ::Shell_NotifyIconW(NIM_MODIFY, &info) != FALSE;
    auto remove = [info]() mutable
    {
        ::Shell_NotifyIconW(NIM_DELETE, &info);
    };
    if (!sent || !window.Dispatcher().After(std::chrono::seconds(12), remove))
    {
        remove();
    }
    return sent;
}

class WSTrayIcon::Impl final : public std::enable_shared_from_this<Impl>
{
  public:
    NOTIFYICONDATAW icon{};
    std::vector<WSMenuItem> menu;
    WSMenu::Result chosen;
    std::function<void()> activate;
    UINT taskbar = ::RegisterWindowMessageW(L"TaskbarCreated");
    static constexpr UINT message = WM_APP + 781;
    ~Impl()
    {
        Remove();
    }
    void Remove()
    {
        if (icon.hWnd)
        {
            ::RemoveWindowSubclass(icon.hWnd, Route, icon.uID);
            ::Shell_NotifyIconW(NIM_DELETE, &icon);
            icon.hWnd = nullptr;
        }
    }
    // 系统重建任务栏后要重新登记图标，不要求应用重启。
    static LRESULT CALLBACK Route(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
    {
        auto self = reinterpret_cast<Impl*>(data)->shared_from_this();
        if (msg == WM_NCDESTROY)
        {
            self->Remove();
        }
        else if (msg == self->taskbar && msg)
        {
            ::Shell_NotifyIconW(NIM_ADD, &self->icon);
        }
        else if (msg == message && wp == id)
        {
            if (auto owner = WSWindow::FromHandle(reinterpret_cast<uintptr_t>(hwnd)))
            {
                if (lp == WM_LBUTTONUP)
                {
                    if (self->activate)
                    {
                        self->activate();
                    }
                    else
                    {
                        owner->Activate();
                    }
                }
                else if (lp == WM_RBUTTONUP && !self->menu.empty())
                {
                    POINT pt{};
                    ::GetCursorPos(&pt);
                    auto client = WSDesktopPlatform::Client(owner->Handle());
                    auto screen = owner->Screen();
                    ::SetForegroundWindow(hwnd);
                    WSMenu::Show(*owner,
                                 {screen.Logical(pt.x - client.x), screen.Logical(pt.y - client.y), 0, 0},
                                 self->menu, self->chosen);
                }
            }
            return 0;
        }
        return ::DefSubclassProc(hwnd, msg, wp, lp);
    }
};

WSTrayIcon::WSTrayIcon() = default;
WSTrayIcon::~WSTrayIcon() = default;

bool WSTrayIcon::Show(WSWindow& window, const std::wstring& tooltip, std::vector<WSMenuItem> menu,
                      WSMenu::Result chosen, std::function<void()> activate)
{
    Hide();
    if (!window.IsOpen())
    {
        return false;
    }
    auto state = std::make_shared<Impl>();
    state->menu = std::move(menu);
    state->chosen = std::move(chosen);
    state->activate = std::move(activate);
    auto& icon = state->icon;
    icon = WSWindowsTray::Icon(reinterpret_cast<HWND>(window.Handle()), WSWindowsTray::Next());
    icon.uFlags |= NIF_TIP | NIF_MESSAGE;
    icon.uCallbackMessage = Impl::message;
    wcsncpy_s(icon.szTip, tooltip.c_str(), _TRUNCATE);
    if (!::SetWindowSubclass(icon.hWnd, Impl::Route, icon.uID, reinterpret_cast<DWORD_PTR>(state.get())) ||
        !::Shell_NotifyIconW(NIM_ADD, &icon))
    {
        return false;
    }
    impl_ = std::move(state);
    return true;
}

bool WSTrayIcon::Visible() const
{
    return impl_ && impl_->icon.hWnd;
}

void WSTrayIcon::Hide()
{
    if (impl_)
    {
        impl_->Remove();
        impl_.reset();
    }
}

void WSTrayIcon::SetTooltip(const std::wstring& tooltip)
{
    if (Visible())
    {
        wcsncpy_s(impl_->icon.szTip, tooltip.c_str(), _TRUNCATE);
        ::Shell_NotifyIconW(NIM_MODIFY, &impl_->icon);
    }
}
