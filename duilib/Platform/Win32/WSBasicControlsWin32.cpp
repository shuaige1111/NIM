#include "duilib/UIlib.h"

std::string NimUi::Utf8(const std::wstring& value)
{
    if (value.empty())
    {
        return {};
    }
    int n = WideCharToMultiByte(CP_UTF8, 0, value.data(), int(value.size()), nullptr, 0, nullptr, nullptr);
    std::string bytes(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, value.data(), int(value.size()), bytes.data(), n, nullptr, nullptr);
    return bytes;
}

bool NimUi::Copy(HWND owner, const std::wstring& value)
{
    if (value.empty() || !::OpenClipboard(owner))
    {
        return false;
    }
    size_t bytes = (value.size() + 1) * sizeof(wchar_t);
    auto handle = GlobalAlloc(GMEM_MOVEABLE, bytes);
    auto memory = handle ? GlobalLock(handle) : nullptr;
    bool ok = false;
    if (memory)
    {
        memcpy(memory, value.c_str(), bytes);
        GlobalUnlock(handle);
        ok = ::EmptyClipboard() && ::SetClipboardData(CF_UNICODETEXT, handle);
    }
    ::CloseClipboard();
    if (!ok && handle)
    {
        GlobalFree(handle);
    }
    return ok;
}

NimDateTime NimUi::LocalTime()
{
    SYSTEMTIME now{};
    ::GetLocalTime(&now);
    return {now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond};
}

// 只在编辑期间创建系统日期控件，滚动和切换页面时不会留下子窗口。
void WSDate::Activate()
{
    if (!IsEnabled() || !GetWindow())
    {
        return;
    }
    auto alive = GetWeakFlag();
    const auto r = GetPosWithScrollOffset();
    auto owner = GetWindow()->GetHWND();
    HWND date =
        ::CreateWindowExW(0, DATETIMEPICK_CLASSW, nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP, r.left, r.top,
                          r.GetWidth(), r.GetHeight(), owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!date)
    {
        return;
    }
    ::SendMessageW(date, WM_SETFONT, (WPARAM)ui::GlobalManager::GetFont(L"small"), TRUE);
    DateTime_SetFormat(date, clock_ ? L"yyyy-MM-dd HH:mm:ss" : L"yyyy-MM-dd");
    SYSTEMTIME initial{WORD(time_.year),   WORD(time_.month),  0, WORD(time_.day), WORD(time_.hour),
                       WORD(time_.minute), WORD(time_.second), 0};
    DateTime_SetSystemtime(date, GDT_VALID, &initial);
    ::SetFocus(date);
    ::PostMessageW(date, WM_KEYDOWN, VK_F4, 0);
    bool accept = true;
    MSG msg{};
    while (::IsWindow(date) && !alive.expired())
    {
        if (!::PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE))
        {
            ::WaitMessage();
            continue;
        }
        // 留下点击消息，由原窗口按按下、抬起的顺序处理。
        if (msg.hwnd == owner &&
            (msg.message == WM_LBUTTONDOWN || msg.message == WM_RBUTTONDOWN || msg.message == WM_CLOSE ||
             msg.message == WM_MOUSEWHEEL || msg.message == WM_NCLBUTTONDOWN))
        {
            break;
        }
        int next = ::GetMessageW(&msg, nullptr, 0, 0);
        if (next <= 0)
        {
            if (!next)
            {
                ::PostQuitMessage(int(msg.wParam));
            }
            break;
        }
        if (msg.message == WM_KEYDOWN &&
            (msg.wParam == VK_RETURN || msg.wParam == VK_ESCAPE || msg.wParam == VK_TAB))
        {
            accept = msg.wParam != VK_ESCAPE;
            break;
        }
        ::TranslateMessage(&msg);
        ::DispatchMessageW(&msg);
        if (!::IsWindow(date) || (::GetFocus() != date && !DateTime_GetMonthCal(date)))
        {
            break;
        }
    }
    SYSTEMTIME t{};
    if (::IsWindow(date))
    {
        if (!alive.expired() && accept && DateTime_GetSystemtime(date, &t) == GDT_VALID)
        {
            SetTime({t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond});
        }
        ::DestroyWindow(date);
        if (::IsWindow(owner) && ::GetActiveWindow() == owner)
        {
            ::SetFocus(owner);
        }
        if (!alive.expired())
        {
            Invalidate();
        }
    }
}
