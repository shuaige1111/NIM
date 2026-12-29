#ifdef NIM_ENABLE_ACCESSIBILITY
#include "WSAutomation.h"
#include <sstream>
#include <iomanip>

using WSRole = WSAccessibleRole;

HRESULT WSAutomation::QueryInterface(REFIID iid, void** result)
{
    if (!result)
    {
        return E_POINTER;
    }
    *result = nullptr;
    if (iid == __uuidof(IUnknown) || iid == __uuidof(IRawElementProviderSimple))
    {
        *result = static_cast<IRawElementProviderSimple*>(this);
    }
    else if (iid == __uuidof(IRawElementProviderFragment))
    {
        *result = static_cast<IRawElementProviderFragment*>(this);
    }
    else if (iid == __uuidof(IRawElementProviderFragmentRoot) && id_ == WSAccessibilityTree::Root)
    {
        *result = static_cast<IRawElementProviderFragmentRoot*>(this);
    }
    else if (iid == __uuidof(IInvokeProvider))
    {
        *result = static_cast<IInvokeProvider*>(this);
    }
    else if (iid == __uuidof(IToggleProvider))
    {
        *result = static_cast<IToggleProvider*>(this);
    }
    else if (iid == __uuidof(IValueProvider))
    {
        *result = static_cast<IValueProvider*>(this);
    }
    else if (iid == __uuidof(IRangeValueProvider))
    {
        *result = static_cast<IRangeValueProvider*>(this);
    }
    else if (iid == __uuidof(IGridProvider))
    {
        *result = static_cast<IGridProvider*>(this);
    }
    else if (iid == __uuidof(IGridItemProvider))
    {
        *result = static_cast<IGridItemProvider*>(this);
    }
    else if (iid == __uuidof(ISelectionProvider))
    {
        *result = static_cast<ISelectionProvider*>(this);
    }
    else if (iid == __uuidof(ISelectionItemProvider))
    {
        *result = static_cast<ISelectionItemProvider*>(this);
    }
    else if (iid == __uuidof(IExpandCollapseProvider))
    {
        *result = static_cast<IExpandCollapseProvider*>(this);
    }
    else if (iid == __uuidof(IScrollItemProvider))
    {
        *result = static_cast<IScrollItemProvider*>(this);
    }
    else if (iid == __uuidof(IVirtualizedItemProvider))
    {
        *result = static_cast<IVirtualizedItemProvider*>(this);
    }
    else if (iid == __uuidof(ITextProvider))
    {
        *result = static_cast<ITextProvider*>(this);
    }
    if (!*result)
    {
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}

HRESULT WSAutomation::get_ProviderOptions(ProviderOptions* result)
{
    *result = ProviderOptions(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
    return S_OK;
}

HRESULT WSAutomation::GetPatternProvider(PATTERNID pattern, IUnknown** result)
{
    *result = nullptr;
    auto n = Node();
    if (!n.id)
    {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    auto r = n.role;
    if (pattern == UIA_InvokePatternId && (r == WSRole::Button || r == WSRole::Item))
    {
        *result = static_cast<IInvokeProvider*>(this);
    }
    if (pattern == UIA_TogglePatternId && r == WSRole::Switch)
    {
        *result = static_cast<IToggleProvider*>(this);
    }
    if (pattern == UIA_ValuePatternId &&
        (r == WSRole::Edit || r == WSRole::Cell || r == WSRole::Chart || r == WSRole::Spin))
    {
        *result = static_cast<IValueProvider*>(this);
    }
    if (pattern == UIA_RangeValuePatternId &&
        (r == WSRole::Spin || r == WSRole::Slider || r == WSRole::Progress))
    {
        *result = static_cast<IRangeValueProvider*>(this);
    }
    if (pattern == UIA_GridPatternId && (r == WSRole::Table || r == WSRole::Tree))
    {
        *result = static_cast<IGridProvider*>(this);
    }
    if (pattern == UIA_GridItemPatternId && r == WSRole::Cell)
    {
        *result = static_cast<IGridItemProvider*>(this);
    }
    if (pattern == UIA_SelectionPatternId &&
        (r == WSRole::Table || r == WSRole::Tree || r == WSRole::List || r == WSRole::Tab))
    {
        *result = static_cast<ISelectionProvider*>(this);
    }
    if (pattern == UIA_SelectionItemPatternId && (r == WSRole::Cell || r == WSRole::Item))
    {
        *result = static_cast<ISelectionItemProvider*>(this);
    }
    if (pattern == UIA_ExpandCollapsePatternId && n.state.expandable)
    {
        *result = static_cast<IExpandCollapseProvider*>(this);
    }
    if (pattern == UIA_ScrollItemPatternId && r == WSRole::Cell)
    {
        *result = static_cast<IScrollItemProvider*>(this);
    }
    if (pattern == UIA_VirtualizedItemPatternId && r == WSRole::Cell && n.state.offscreen)
    {
        *result = static_cast<IVirtualizedItemProvider*>(this);
    }
    if (pattern == UIA_TextPatternId && r == WSRole::Edit && !n.state.password)
    {
        *result = static_cast<ITextProvider*>(this);
    }
    if (*result)
    {
        AddRef();
    }
    return S_OK;
}

int WSAutomation::Type(WSRole role)
{
    switch (role)
    {
    case WSRole::Window:
        return UIA_WindowControlTypeId;
    case WSRole::Button:
        return UIA_ButtonControlTypeId;
    case WSRole::Switch:
        return UIA_CheckBoxControlTypeId;
    case WSRole::Spin:
        return UIA_SpinnerControlTypeId;
    case WSRole::Slider:
        return UIA_SliderControlTypeId;
    case WSRole::Table:
        return UIA_DataGridControlTypeId;
    case WSRole::Tree:
        return UIA_TreeControlTypeId;
    case WSRole::Cell:
        return UIA_DataItemControlTypeId;
    case WSRole::Edit:
        return UIA_EditControlTypeId;
    case WSRole::Text:
        return UIA_TextControlTypeId;
    case WSRole::Chart:
        return UIA_ImageControlTypeId;
    case WSRole::Progress:
        return UIA_ProgressBarControlTypeId;
    case WSRole::List:
        return UIA_ListControlTypeId;
    case WSRole::Item:
        return UIA_ListItemControlTypeId;
    case WSRole::Tab:
        return UIA_TabControlTypeId;
    default:
        return UIA_GroupControlTypeId;
    }
}

HRESULT WSAutomation::GetPropertyValue(PROPERTYID property, VARIANT* value)
{
    ::VariantInit(value);
    auto n = Node();
    if (!n.id)
    {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    auto string = [&](const std::wstring& text)
    {
        value->vt = VT_BSTR;
        value->bstrVal = ::SysAllocStringLen(text.data(), UINT(text.size()));
    };
    auto boolean = [&](bool flag)
    {
        value->vt = VT_BOOL;
        value->boolVal = flag ? VARIANT_TRUE : VARIANT_FALSE;
    };
    auto integer = [&](int i)
    {
        value->vt = VT_I4;
        value->lVal = i;
    };
    switch (property)
    {
    case UIA_NamePropertyId:
        string(n.name);
        break;
    case UIA_HelpTextPropertyId:
        string(n.description + (n.unit.empty() ? L"" : L" " + n.unit));
        break;
    case UIA_AutomationIdPropertyId:
        string(n.automationId);
        break;
    case UIA_FrameworkIdPropertyId:
        string(L"NIM");
        break;
    case UIA_ControlTypePropertyId:
        integer(Type(n.role));
        break;
    case UIA_IsEnabledPropertyId:
        boolean(n.state.enabled);
        break;
    case UIA_IsKeyboardFocusablePropertyId:
        boolean(n.state.focusable);
        break;
    case UIA_HasKeyboardFocusPropertyId:
        boolean(n.state.focused);
        break;
    case UIA_IsOffscreenPropertyId:
        boolean(n.state.offscreen);
        break;
    case UIA_IsPasswordPropertyId:
        boolean(n.state.password);
        break;
    case UIA_IsContentElementPropertyId:
    case UIA_IsControlElementPropertyId:
        boolean(true);
        break;
    case UIA_ValueValuePropertyId:
        if (!n.state.password)
        {
            string(n.value);
        }
        break;
    case UIA_RangeValueValuePropertyId:
        value->vt = VT_R8;
        value->dblVal = n.current;
        break;
    case UIA_ToggleToggleStatePropertyId:
        integer(n.state.checked ? ToggleState_On : ToggleState_Off);
        break;
    case UIA_ExpandCollapseExpandCollapseStatePropertyId:
        integer(n.state.expanded ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed);
        break;
    case UIA_LabeledByPropertyId:
        if (n.labelledBy)
        {
            value->vt = VT_UNKNOWN;
            value->punkVal = static_cast<IRawElementProviderSimple*>(Make(n.labelledBy));
        }
        break;
    case UIA_BoundingRectanglePropertyId:
    {
        value->vt = VT_ARRAY | VT_R8;
        value->parray = SafeArrayCreateVector(VT_R8, 0, 4);
        if (!value->parray)
        {
            return E_OUTOFMEMORY;
        }
        double numbers[] = {double(n.bounds.x), double(n.bounds.y), double(n.bounds.w), double(n.bounds.h)};
        for (LONG i = 0; i < 4; ++i)
        {
            SafeArrayPutElement(value->parray, &i, &numbers[i]);
        }
        break;
    }
    }
    return S_OK;
}

HRESULT WSAutomation::get_HostRawElementProvider(IRawElementProviderSimple** result)
{
    *result = nullptr;
    if (id_ == WSAccessibilityTree::Root)
    {
        return UiaHostProviderFromHwnd(reinterpret_cast<HWND>(tree_->Window()), result);
    }
    return S_OK;
}

HRESULT WSAutomation::Navigate(NavigateDirection direction, IRawElementProviderFragment** result)
{
    *result = nullptr;
    auto n = Node();
    if (!n.id)
    {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    uint64_t next = 0;
    if (direction == NavigateDirection_Parent)
    {
        next = n.parent;
    }
    else if (direction == NavigateDirection_FirstChild)
    {
        next = tree_->Child(id_, 0);
    }
    else if (direction == NavigateDirection_LastChild && tree_->Count(id_))
    {
        next = tree_->Child(id_, tree_->Count(id_) - 1);
    }
    else if (n.parent &&
             (direction == NavigateDirection_NextSibling || direction == NavigateDirection_PreviousSibling))
    {
        int i = tree_->Index(id_) + (direction == NavigateDirection_NextSibling ? 1 : -1);
        if (i >= 0)
        {
            next = tree_->Child(n.parent, size_t(i));
        }
    }
    *result = Make(next);
    return S_OK;
}

HRESULT WSAutomation::GetRuntimeId(SAFEARRAY** result)
{
    *result = nullptr;
    if (id_ == WSAccessibilityTree::Root)
    {
        return S_OK;
    }
    auto array = SafeArrayCreateVector(VT_I4, 0, 3);
    if (!array)
    {
        return E_OUTOFMEMORY;
    }
    LONG values[] = {UiaAppendRuntimeId, LONG(id_ >> 32), LONG(id_)};
    for (LONG i = 0; i < 3; ++i)
    {
        SafeArrayPutElement(array, &i, &values[i]);
    }
    *result = array;
    return S_OK;
}

HRESULT WSAutomation::get_BoundingRectangle(UiaRect* result)
{
    auto n = Node();
    auto r = n.bounds;
    *result = {double(r.x), double(r.y), double(r.w), double(r.h)};
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_FragmentRoot(IRawElementProviderFragmentRoot** result)
{
    *result = Make(WSAccessibilityTree::Root);
    return *result ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::ElementProviderFromPoint(double x, double y, IRawElementProviderFragment** result)
{
    *result = Make(tree_->Hit(int(x), int(y)));
    return S_OK;
}

HRESULT WSAutomation::GetFocus(IRawElementProviderFragment** result)
{
    *result = Make(tree_->Focused());
    return S_OK;
}

HRESULT WSAutomation::Do(WSAccessibleAction action, const std::wstring& value, int start, int end)
{
    auto n = Node();
    if (!n.id)
    {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    if (!n.state.enabled)
    {
        return UIA_E_ELEMENTNOTENABLED;
    }
    return tree_->Perform(id_, action, value, start, end) ? S_OK : UIA_E_INVALIDOPERATION;
}

HRESULT WSAutomation::get_Value(BSTR* value)
{
    auto n = Node();
    *value = nullptr;
    if (!n.id)
    {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    if (n.state.password)
    {
        return E_ACCESSDENIED;
    }
    *value = SysAllocString(n.value.c_str());
    return S_OK;
}

HRESULT WSAutomation::SetValue(LPCWSTR value)
{
    return value ? Do(WSAccessibleAction::SetValue, value) : E_INVALIDARG;
}

HRESULT WSAutomation::SetValue(double value)
{
    if (!std::isfinite(value))
    {
        return E_INVALIDARG;
    }
    std::wostringstream text;
    text.imbue(std::locale::classic());
    text << std::setprecision(17) << value;
    return Do(WSAccessibleAction::SetValue, text.str());
}

HRESULT WSAutomation::GetItem(int row, int column, IRawElementProviderSimple** result)
{
    *result = nullptr;
    auto n = Node();
    if (!n.id)
    {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    if (row < 0 || row >= n.rows || column < 0 || column >= n.columns)
    {
        return E_INVALIDARG;
    }
    *result = Make(tree_->Child(id_, size_t(row) * n.columns + column));
    return *result ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_ContainingGrid(IRawElementProviderSimple** result)
{
    *result = Make(Node().parent);
    return *result ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_SelectionContainer(IRawElementProviderSimple** result)
{
    return get_ContainingGrid(result);
}

HRESULT WSAutomation::get_ToggleState(ToggleState* result)
{
    auto n = Node();
    *result = n.state.checked ? ToggleState_On : ToggleState_Off;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_IsReadOnly(BOOL* result)
{
    auto n = Node();
    *result = n.state.readOnly || n.role == WSRole::Chart;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_Value(double* result)
{
    auto n = Node();
    *result = n.current;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_Minimum(double* result)
{
    auto n = Node();
    *result = n.minimum;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_Maximum(double* result)
{
    auto n = Node();
    *result = n.maximum;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_SmallChange(double* result)
{
    auto n = Node();
    *result = n.step;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_LargeChange(double* result)
{
    auto n = Node();
    *result = n.step * 10;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_RowCount(int* result)
{
    auto n = Node();
    *result = n.rows;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_ColumnCount(int* result)
{
    auto n = Node();
    *result = n.columns;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_Row(int* result)
{
    auto n = Node();
    *result = n.row;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_Column(int* result)
{
    auto n = Node();
    *result = n.column;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_IsSelected(BOOL* result)
{
    auto n = Node();
    *result = n.state.selected;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

HRESULT WSAutomation::get_ExpandCollapseState(ExpandCollapseState* result)
{
    auto n = Node();
    *result = n.state.expandable
                  ? (n.state.expanded ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed)
                  : ExpandCollapseState_LeafNode;
    return n.id ? S_OK : UIA_E_ELEMENTNOTAVAILABLE;
}

#endif
