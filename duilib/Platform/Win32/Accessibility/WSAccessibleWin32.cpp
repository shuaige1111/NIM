#ifdef NIM_ENABLE_ACCESSIBILITY
#include "StdAfx.h"
#undef min
#undef max
#include "WSAutomation.h"
#include "duilib/Platform/Win32/WSHost.h"
#include "duilib/Platform/Win32/WSDpiScope.h"
#include "WSAccessibleWin32.h"
#include "duilib/Widgets/WSApplication.h"
#include "duilib/Widgets/WSOverlay.h"

void WSAccessibleWin32::Visit(ui::Window& window, ui::Control* child, uint64_t parent, bool enabled)
{
    if (!child || !child->IsVisible() || child->GetPos().GetWidth() <= 0 || child->GetPos().GetHeight() <= 0)
    {
        return;
    }
    auto id = reinterpret_cast<uintptr_t>(window.GetHWND());
    enabled = enabled && child->IsEnabled();
    if (auto* host = dynamic_cast<WSHost*>(child))
    {
        auto w = host->Widget();
        if (WSAccessibility::Hidden(*w))
        {
            return;
        }
        parent = WSAccessibility::Add(
            id, w, parent,
            [host, weak = std::weak_ptr<WSWidget>(w), id, lifetime = host->GetWeakFlag()]
            {
                auto live = weak.lock();
                if (!lifetime.expired() && live && live->window == id)
                {
                    host->SetFocus();
                }
            },
            enabled);
    }
    else if (auto* label = dynamic_cast<ui::Label*>(child))
    {
        auto* button = dynamic_cast<ui::Button*>(child);
        WSAccessibleNode node;
        node.name = label->GetText();
        node.automationId = child->GetName();
        node.parent = parent;
        node.state.enabled = enabled;
        node.state.focusable = button != nullptr;
        node.state.focused = child->IsFocused();
        node.role = button ? WSAccessibleRole::Button : WSAccessibleRole::Text;
        auto box = child->GetPos();
        POINT p{box.left, box.top};
        ::ClientToScreen(window.GetHWND(), &p);
        node.bounds = {p.x, p.y, box.GetWidth(), box.GetHeight()};
        auto key = node.automationId;
        auto* owner = &window;
        parent = WSAccessibility::Native(
            id, reinterpret_cast<uintptr_t>(child), std::move(node),
            [owner, child, key, lifetime = child->GetWeakFlag()](WSAccessibleAction action, const auto&)
            {
                if (lifetime.expired() || (!key.empty() && owner->FindControl(key) != child))
                {
                    return false;
                }
                if (action == WSAccessibleAction::Focus)
                {
                    child->SetFocus();
                    return true;
                }
                if (action == WSAccessibleAction::Invoke)
                {
                    child->Activate();
                    return true;
                }
                return false;
            });
    }
    if (auto* box = dynamic_cast<ui::Box*>(child))
    {
        for (int i = 0; i < box->GetCount(); ++i)
        {
            Visit(window, box->GetItemAt(i), parent, enabled);
        }
    }
}

void WSAccessibleWin32::Collect(ui::Window& window)
{
    HWND handle = window.GetHWND();
    auto id = reinterpret_cast<uintptr_t>(handle);
    if (!window.GetRoot() ||
        (!WSAccessibility::Tree(id) && !WSInspector::Enabled(id) && !::UiaClientsAreListening()))
    {
        return;
    }
    static thread_local WSAccessibleWin32 provider;
    RECT client{};
    POINT origin{};
    ::GetClientRect(handle, &client);
    ::ClientToScreen(handle, &origin);
    wchar_t title[512]{};
    ::GetWindowTextW(handle, title, 512);
    WSAccessibility::Begin(id, {origin.x, origin.y, client.right, client.bottom}, title,
                           WSDpiScope::Dpi(handle) / 96., &provider);
    Visit(window, window.GetRoot(), WSAccessibilityTree::Root, true);
    WSAccessibility::End(id);
}

LRESULT WSAccessibleWin32::Object(ui::Window& window, WPARAM key, LPARAM data)
{
    auto hwnd = window.GetHWND();
    auto id = reinterpret_cast<uintptr_t>(hwnd);
    if (!window.GetRoot() || static_cast<LONG>(data) != UiaRootObjectId)
    {
        return 0;
    }
    if (!WSAccessibility::Tree(id))
    {
        WSAccessibility::Begin(id, {}, L"", 1, nullptr);
    }
    Collect(window);
    auto* root = new WSAutomation(WSAccessibility::Tree(id), WSAccessibilityTree::Root);
    auto result = ::UiaReturnRawElementProvider(hwnd, key, data, root);
    root->Release();
    return result;
}

void WSAccessibleWin32::Remove(uintptr_t window)
{
    ::UiaReturnRawElementProvider(reinterpret_cast<HWND>(window), 0, 0, nullptr);
}

void WSAccessibleWin32::Notify(uintptr_t window, WSAccessibleEvent event, const WSAccessibleNode& before,
                               const WSAccessibleNode& after)
{
    if (!::UiaClientsAreListening())
    {
        return;
    }
    auto tree = WSAccessibility::Tree(window);
    if (!tree || !after.id)
    {
        return;
    }
    auto* provider = new WSAutomation(tree, after.id);
    if (event == WSAccessibleEvent::Structure)
    {
        ::UiaRaiseStructureChangedEvent(provider, StructureChangeType_ChildrenInvalidated, nullptr, 0);
    }
    else if (event == WSAccessibleEvent::Focus || event == WSAccessibleEvent::Selection ||
             event == WSAccessibleEvent::Text)
    {
        const auto type = event == WSAccessibleEvent::Focus      ? UIA_AutomationFocusChangedEventId
                          : event == WSAccessibleEvent::Text     ? UIA_Text_TextChangedEventId
                          : after.role == WSAccessibleRole::Edit ? UIA_Text_TextSelectionChangedEventId
                                                                 : UIA_Selection_InvalidatedEventId;
        ::UiaRaiseAutomationEvent(provider, type);
    }
    else
    {
        PROPERTYID property = UIA_ValueValuePropertyId;
        VARIANT oldValue{}, newValue{};
        if (event == WSAccessibleEvent::Bounds)
        {
            property = UIA_BoundingRectanglePropertyId;
        }
        else if (event == WSAccessibleEvent::Name)
        {
            property = UIA_NamePropertyId;
        }
        else if (event == WSAccessibleEvent::State)
        {
            property = before.state.checked != after.state.checked ? UIA_ToggleToggleStatePropertyId
                       : before.state.expanded != after.state.expanded
                           ? UIA_ExpandCollapseExpandCollapseStatePropertyId
                           : UIA_IsEnabledPropertyId;
        }
        else if (before.current != after.current)
        {
            property = UIA_RangeValueValuePropertyId;
        }
        provider->GetPropertyValue(property, &newValue);
        if (property == UIA_RangeValueValuePropertyId)
        {
            oldValue.vt = VT_R8;
            oldValue.dblVal = before.current;
        }
        if (property == UIA_ValueValuePropertyId || property == UIA_NamePropertyId)
        {
            oldValue.vt = VT_BSTR;
            oldValue.bstrVal =
                ::SysAllocString((property == UIA_NamePropertyId ? before.name : before.value).c_str());
        }
        ::UiaRaiseAutomationPropertyChangedEvent(provider, property, oldValue, newValue);
        ::VariantClear(&oldValue);
        ::VariantClear(&newValue);
    }
    provider->Release();
}

#endif
