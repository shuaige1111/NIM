#include "StdAfx.h"
#include "WSDpiScope.h"

UINT WSDpiScope::Dpi(HWND window)
{
    if (!window || !ui::DpiManager::GetInstance()->IsAdaptDPI())
    {
        return 96;
    }
    auto current = reinterpret_cast<UINT_PTR>(::GetPropW(window, L"Nim.WindowDpi"));
    if (!current)
    {
        current = ui::DpiManager::GetMonitorDPI(::MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
        if (current < 96)
        {
            current = 96;
        }
        ::SetPropW(window, L"Nim.WindowDpi", reinterpret_cast<HANDLE>(current));
    }
    return UINT(current);
}

WSDpiScope::WSDpiScope(HWND window)
{
    auto* manager = ui::DpiManager::GetInstance();
    previous_ = ::MulDiv(manager->GetScale(), 96, 100);
    manager->SetScale(Dpi(window));
}

WSDpiScope::~WSDpiScope()
{
    ui::DpiManager::GetInstance()->SetScale(previous_);
}

void WSDpiScope::ScaleChild(ui::Control& control, int previous)
{
    auto logical = [previous](int pixels)
    {
        return ::MulDiv(pixels, 100, previous);
    };
    if (control.GetFixedWidth() > 0)
    {
        control.SetFixedWidth(logical(control.GetFixedWidth()), false);
    }
    if (control.GetFixedHeight() > 0)
    {
        control.SetFixedHeight(logical(control.GetFixedHeight()));
    }
    if (control.GetMinWidth() > 0)
    {
        control.SetMinWidth(logical(control.GetMinWidth()));
    }
    if (control.GetMinHeight() > 0)
    {
        control.SetMinHeight(logical(control.GetMinHeight()));
    }
    if (control.GetMaxWidth() > 0 && control.GetMaxWidth() < 9999999)
    {
        control.SetMaxWidth(logical(control.GetMaxWidth()));
    }
    if (control.GetMaxHeight() > 0 && control.GetMaxHeight() < 9999999)
    {
        control.SetMaxHeight(logical(control.GetMaxHeight()));
    }
    auto insets = [logical](ui::UiRect r)
    {
        return ui::UiRect(logical(r.left), logical(r.top), logical(r.right), logical(r.bottom));
    };
    control.SetMargin(insets(control.GetMargin()));
    if (auto* box = dynamic_cast<ui::Box*>(&control))
    {
        if (auto* layout = box->GetLayout())
        {
            layout->SetPadding(insets(layout->GetPadding()));
            layout->SetChildMargin(logical(layout->GetChildMargin()));
        }
        for (int i = 0; i < box->GetCount(); ++i)
        {
            ScaleChild(*box->GetItemAt(i), previous);
        }
    }
}

void WSDpiScope::Change(ui::Window& window, UINT dpi, const RECT* suggested)
{
    HWND hwnd = window.GetHWND();
    if (dpi < 96 || !hwnd)
    {
        return;
    }
    const int previous = ui::DpiManager::GetInstance()->GetScale();
    auto minimum = window.GetMinInfo();
    auto maximum = window.GetMaxInfo();
    auto caption = window.GetCaptionRect();
    auto border = window.GetSizeBox();
    ::SetPropW(hwnd, L"Nim.WindowDpi", reinterpret_cast<HANDLE>(UINT_PTR(dpi)));
    ui::DpiManager::GetInstance()->SetScale(dpi);
    const int current = ui::DpiManager::GetInstance()->GetScale();
    if (previous != current && previous > 0)
    {
        auto logical = [previous](int pixel)
        {
            return ::MulDiv(pixel, 100, previous);
        };
        caption = {logical(caption.left), logical(caption.top), logical(caption.right),
                   logical(caption.bottom)};
        window.SetCaptionRect(caption);
        window.SetSizeBox({::MulDiv(border.left, current, previous), ::MulDiv(border.top, current, previous),
                           ::MulDiv(border.right, current, previous),
                           ::MulDiv(border.bottom, current, previous)});
        window.SetMinInfo(logical(minimum.cx), logical(minimum.cy));
        window.SetMaxInfo(logical(maximum.cx), logical(maximum.cy));
        if (auto* root = window.GetRoot())
        {
            ScaleChild(*root, previous);
            root->Arrange();
        }
    }
    if (suggested)
    {
        ::SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                       suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    ::InvalidateRect(hwnd, nullptr, FALSE);
}
