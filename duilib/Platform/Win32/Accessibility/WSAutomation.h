#pragma once
#ifdef NIM_ENABLE_ACCESSIBILITY
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <UIAutomation.h>
#include "duilib/Accessibility/WSAccessibility.h"
#include <atomic>
#include <limits>

class WSAutomation final : public IRawElementProviderSimple,
                           public IRawElementProviderFragment,
                           public IRawElementProviderFragmentRoot,
                           public IInvokeProvider,
                           public IToggleProvider,
                           public IValueProvider,
                           public IRangeValueProvider,
                           public IGridProvider,
                           public IGridItemProvider,
                           public ISelectionItemProvider,
                           public ISelectionProvider,
                           public IExpandCollapseProvider,
                           public IScrollItemProvider,
                           public IVirtualizedItemProvider,
                           public ITextProvider
{
  public:
    WSAutomation(std::shared_ptr<WSAccessibilityTree> tree, uint64_t id) : tree_(std::move(tree)), id_(id)
    {
    }
    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return ++references_;
    }
    ULONG STDMETHODCALLTYPE Release() override
    {
        auto count = --references_;
        if (!count)
        {
            delete this;
        }
        return count;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override;
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* result) override;
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID pattern, IUnknown** result) override;
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID property, VARIANT* value) override;
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** result) override;
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection direction,
                                       IRawElementProviderFragment** result) override;
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** result) override;
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* result) override;
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** result) override
    {
        *result = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFocus() override
    {
        return Do(WSAccessibleAction::Focus);
    }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** result) override;
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double x, double y,
                                                       IRawElementProviderFragment** result) override;
    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment** result) override;
    HRESULT STDMETHODCALLTYPE Invoke() override
    {
        return Do(WSAccessibleAction::Invoke);
    }
    HRESULT STDMETHODCALLTYPE Toggle() override
    {
        return Do(WSAccessibleAction::Toggle);
    }
    HRESULT STDMETHODCALLTYPE get_ToggleState(ToggleState* result) override;
    HRESULT STDMETHODCALLTYPE get_Value(BSTR* value) override;
    HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR value) override;
    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL* result) override;
    HRESULT STDMETHODCALLTYPE get_Value(double* value) override;
    HRESULT STDMETHODCALLTYPE SetValue(double value) override;
    HRESULT STDMETHODCALLTYPE get_Minimum(double* result) override;
    HRESULT STDMETHODCALLTYPE get_Maximum(double* result) override;
    HRESULT STDMETHODCALLTYPE get_SmallChange(double* result) override;
    HRESULT STDMETHODCALLTYPE get_LargeChange(double* result) override;
    HRESULT STDMETHODCALLTYPE GetItem(int row, int column, IRawElementProviderSimple** result) override;
    HRESULT STDMETHODCALLTYPE get_RowCount(int* result) override;
    HRESULT STDMETHODCALLTYPE get_ColumnCount(int* result) override;
    HRESULT STDMETHODCALLTYPE get_Row(int* result) override;
    HRESULT STDMETHODCALLTYPE get_Column(int* result) override;
    HRESULT STDMETHODCALLTYPE get_RowSpan(int* result) override
    {
        *result = 1;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_ColumnSpan(int* result) override
    {
        *result = 1;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_ContainingGrid(IRawElementProviderSimple** result) override;
    HRESULT STDMETHODCALLTYPE get_IsSelected(BOOL* result) override;
    HRESULT STDMETHODCALLTYPE get_SelectionContainer(IRawElementProviderSimple** result) override;
    HRESULT STDMETHODCALLTYPE Select() override
    {
        return Do(WSAccessibleAction::Select);
    }
    HRESULT STDMETHODCALLTYPE AddToSelection() override
    {
        return Select();
    }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override
    {
        return UIA_E_INVALIDOPERATION;
    }
    HRESULT STDMETHODCALLTYPE Expand() override
    {
        return Do(WSAccessibleAction::Expand);
    }
    HRESULT STDMETHODCALLTYPE Collapse() override
    {
        return Do(WSAccessibleAction::Collapse);
    }
    HRESULT STDMETHODCALLTYPE get_ExpandCollapseState(ExpandCollapseState* result) override;
    HRESULT STDMETHODCALLTYPE ScrollIntoView() override
    {
        return Do(WSAccessibleAction::ScrollIntoView);
    }
    HRESULT STDMETHODCALLTYPE Realize() override
    {
        return ScrollIntoView();
    }
    HRESULT STDMETHODCALLTYPE get_CanSelectMultiple(BOOL* available) override
    {
        *available = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_IsSelectionRequired(BOOL* required) override
    {
        *required = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetSelection(SAFEARRAY** result) override;
    HRESULT STDMETHODCALLTYPE GetVisibleRanges(SAFEARRAY** result) override;
    HRESULT STDMETHODCALLTYPE RangeFromChild(IRawElementProviderSimple*, ITextRangeProvider** result) override
    {
        *result = nullptr;
        return E_INVALIDARG;
    }
    HRESULT STDMETHODCALLTYPE RangeFromPoint(UiaPoint point, ITextRangeProvider** result) override;
    HRESULT STDMETHODCALLTYPE get_DocumentRange(ITextRangeProvider** result) override;
    HRESULT STDMETHODCALLTYPE get_SupportedTextSelection(SupportedTextSelection* result) override
    {
        *result = SupportedTextSelection_Single;
        return S_OK;
    }
    friend class WSAutomationText;
    WSAccessibleNode Node() const
    {
        return tree_->Node(id_);
    }
    HRESULT Do(WSAccessibleAction action, const std::wstring& value = {}, int start = 0, int end = 0);
    static int Type(WSAccessibleRole role);

  private:
    std::atomic<ULONG> references_{1};
    std::shared_ptr<WSAccessibilityTree> tree_;
    uint64_t id_;
    WSAutomation* Make(uint64_t id) const
    {
        return id && tree_->Node(id).id ? new (std::nothrow) WSAutomation(tree_, id) : nullptr;
    }
};
#endif
