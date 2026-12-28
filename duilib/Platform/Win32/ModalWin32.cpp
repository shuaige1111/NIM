#include "duilib/UIlib.h"
#include "core/NimLog.h"
#include <dwmapi.h>
#include <utility>

// 只记录本次禁用的所有者，嵌套弹窗不能提前启用更外层的窗口。
void ui::Window::BeginModal(HWND owner)
{
    m_modalOwner = owner;
    m_ownerDisabled = ::IsWindowEnabled(owner) != FALSE;
    const BOOL disableTransitions = TRUE;
    ::DwmSetWindowAttribute(m_hWnd, DWMWA_TRANSITIONS_FORCEDISABLED, &disableTransitions,
                            sizeof(disableTransitions));
    if (m_ownerDisabled)
    {
        ::EnableWindow(owner, FALSE);
    }
    NimLog::Info("ui.modal.open");
    ShowWindow(true, true);
}

// 必须在默认关窗处理隐藏子窗口前归还激活状态，避免桌面或其他窗口闪到前面。
void ui::Window::RestoreModalOwner()
{
    HWND owner = std::exchange(m_modalOwner, nullptr);
    if (!owner)
    {
        return;
    }
    NimLog::Info("ui.modal.close");
    if (!std::exchange(m_ownerDisabled, false) || !::IsWindow(owner))
    {
        return;
    }
    ::EnableWindow(owner, TRUE);
    const HWND active = ::GetActiveWindow();
    if (::IsWindowVisible(owner) && (active == m_hWnd || (active && ::GetWindow(active, GW_OWNER) == m_hWnd)))
    {
        ::SetActiveWindow(owner);
    }
}

void ui::Window::ShowModalFake(HWND owner)
{
    if (m_modalOwner || !::IsWindow(m_hWnd) || !::IsWindow(owner) || ::GetWindow(m_hWnd, GW_OWNER) != owner)
    {
        return;
    }
    BeginModal(owner);
}

void ui::Window::ShowModal(HWND owner)
{
    const HWND dialog = m_hWnd;
    if (m_modalOwner || !::IsWindow(dialog) || !::IsWindow(owner) || ::GetWindow(dialog, GW_OWNER) != owner)
    {
        return;
    }
    // 先限制到所有者所在屏幕的工作区，调整尺寸时不激活弹窗。
    MONITORINFO monitor{sizeof(monitor)};
    RECT rect{};
    ::GetWindowRect(dialog, &rect);
    if (::GetMonitorInfoW(::MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor))
    {
        ::SetWindowPos(dialog, nullptr, 0, 0,
                       (std::min)(rect.right - rect.left, monitor.rcWork.right - monitor.rcWork.left - 12),
                       (std::min)(rect.bottom - rect.top, monitor.rcWork.bottom - monitor.rcWork.top - 12),
                       SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    CenterWindow();
    BeginModal(owner);
    MSG message{};
    // 所有者收到退出消息时保留原退出码，让外层消息循环也能结束。
    while (::IsWindow(dialog))
    {
        const int result = ::GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0)
        {
            RestoreModalOwner();
            if (::IsWindow(dialog))
            {
                ::DestroyWindow(dialog);
            }
            if (result == 0)
            {
                ::PostQuitMessage(static_cast<int>(message.wParam));
            }
            else
            {
                NimLog::Error("ui.modal.message_loop_failed");
            }
            break;
        }
        ::TranslateMessage(&message);
        ::DispatchMessageW(&message);
    }
}
