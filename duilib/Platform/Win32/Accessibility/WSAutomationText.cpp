#ifdef NIM_ENABLE_ACCESSIBILITY
#include "WSAutomation.h"
#include "duilib/Widgets/WSText.h"
#include <cwctype>

class WSAutomationText final : public ITextRangeProvider
{
  public:
    WSAutomationText(WSAutomation* source, int first, int last) : owner_(source), first_(first), last_(last)
    {
        owner_->AddRef();
    }
    ~WSAutomationText()
    {
        owner_->Release();
    }
    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return ++references_;
    }
    ULONG STDMETHODCALLTYPE Release() override
    {
        auto n = --references_;
        if (!n)
        {
            delete this;
        }
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override
    {
        if (!result)
        {
            return E_POINTER;
        }
        *result = nullptr;
        if (iid != __uuidof(IUnknown) && iid != __uuidof(ITextRangeProvider))
        {
            return E_NOINTERFACE;
        }
        *result = static_cast<ITextRangeProvider*>(this);
        AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Clone(ITextRangeProvider** result) override
    {
        *result = new WSAutomationText(owner_, first_, last_);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Compare(ITextRangeProvider* other, BOOL* result) override
    {
        auto* range = dynamic_cast<WSAutomationText*>(other);
        *result = range && range->owner_->Node().id == owner_->Node().id && range->first_ == first_ &&
                  range->last_ == last_;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CompareEndpoints(TextPatternRangeEndpoint from, ITextRangeProvider* other,
                                               TextPatternRangeEndpoint to, int* result) override
    {
        auto* range = dynamic_cast<WSAutomationText*>(other);
        if (!range || range->owner_->Node().id != owner_->Node().id)
        {
            return E_INVALIDARG;
        }
        *result = End(from) - range->End(to);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE ExpandToEnclosingUnit(TextUnit unit) override
    {
        auto n = Read();
        if (!n.id)
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        if (unit == TextUnit_Character)
        {
            last_ = int(WSTextCursor::Next(n.value, first_));
        }
        else if (unit == TextUnit_Line || unit == TextUnit_Paragraph || unit == TextUnit_Word)
        {
            auto stop = [unit](wchar_t c)
            {
                return unit == TextUnit_Word ? std::iswspace(c) != 0 : c == L'\n';
            };
            while (first_ && !stop(n.value[first_ - 1]))
            {
                --first_;
            }
            last_ = first_;
            while (last_ < int(n.value.size()) && !stop(n.value[last_]))
            {
                ++last_;
            }
            if (last_ < int(n.value.size()))
            {
                ++last_;
            }
        }
        else
        {
            first_ = 0;
            last_ = int(n.value.size());
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE FindAttribute(TEXTATTRIBUTEID, VARIANT, BOOL,
                                            ITextRangeProvider** result) override
    {
        *result = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE FindText(BSTR text, BOOL backward, BOOL ignoreCase,
                                       ITextRangeProvider** result) override
    {
        *result = nullptr;
        auto n = Read();
        if (!text || !n.id)
        {
            return E_INVALIDARG;
        }
        auto input = n.value.substr(first_, last_ - first_);
        std::wstring query = text;
        if (ignoreCase)
        {
            for (auto& c : input)
            {
                c = wchar_t(std::towlower(c));
            }
            for (auto& c : query)
            {
                c = wchar_t(std::towlower(c));
            }
        }
        auto i = backward ? input.rfind(query) : input.find(query);
        if (i != std::wstring::npos)
        {
            *result = new WSAutomationText(owner_, first_ + int(i), first_ + int(i + query.size()));
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetAttributeValue(TEXTATTRIBUTEID attribute, VARIANT* result) override
    {
        VariantInit(result);
        if (attribute == UIA_IsReadOnlyAttributeId)
        {
            result->vt = VT_BOOL;
            result->boolVal = owner_->Node().state.readOnly ? VARIANT_TRUE : VARIANT_FALSE;
            return S_OK;
        }
        result->vt = VT_UNKNOWN;
        return UiaGetReservedNotSupportedValue(&result->punkVal);
    }
    HRESULT STDMETHODCALLTYPE GetBoundingRectangles(SAFEARRAY** result) override
    {
        auto n = Read();
        auto rects = owner_->tree_->TextBounds(n.id, first_, last_);
        *result = SafeArrayCreateVector(VT_R8, 0, ULONG(rects.size()) * 4);
        if (!*result)
        {
            return E_OUTOFMEMORY;
        }
        LONG index = 0;
        for (auto& r : rects)
        {
            for (double v : {double(r.x), double(r.y), double(r.w), double(r.h)})
            {
                SafeArrayPutElement(*result, &index, &v);
                ++index;
            }
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetEnclosingElement(IRawElementProviderSimple** result) override
    {
        *result = owner_;
        owner_->AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetText(int maximum, BSTR* result) override
    {
        auto n = Read();
        *result = nullptr;
        if (!n.id)
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        auto count = maximum < 0 ? last_ - first_ : std::min(maximum, last_ - first_);
        *result = SysAllocStringLen(n.value.data() + first_, count);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Move(TextUnit unit, int count, int* moved) override
    {
        auto n = Read();
        if (!n.id)
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        bool expand = first_ != last_;
        *moved = Advance(n.value, first_, unit, count);
        last_ = first_;
        if (expand)
        {
            return ExpandToEnclosingUnit(unit);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE MoveEndpointByUnit(TextPatternRangeEndpoint end, TextUnit unit, int count,
                                                 int* moved) override
    {
        auto n = Read();
        if (!n.id)
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        *moved = Advance(n.value, End(end), unit, count);
        Align(end);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE MoveEndpointByRange(TextPatternRangeEndpoint end, ITextRangeProvider* other,
                                                  TextPatternRangeEndpoint to) override
    {
        auto* range = dynamic_cast<WSAutomationText*>(other);
        if (!range || range->owner_->Node().id != owner_->Node().id)
        {
            return E_INVALIDARG;
        }
        End(end) = range->End(to);
        Align(end);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Select() override
    {
        return owner_->Do(WSAccessibleAction::SetSelection, {}, first_, last_);
    }
    HRESULT STDMETHODCALLTYPE AddToSelection() override
    {
        return Select();
    }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override
    {
        return owner_->Do(WSAccessibleAction::SetSelection, {}, first_, first_);
    }
    HRESULT STDMETHODCALLTYPE ScrollIntoView(BOOL) override
    {
        return owner_->SetFocus();
    }
    HRESULT STDMETHODCALLTYPE GetChildren(SAFEARRAY** result) override
    {
        *result = SafeArrayCreateVector(VT_UNKNOWN, 0, 0);
        return S_OK;
    }

  private:
    std::atomic<ULONG> references_{1};
    WSAutomation* owner_;
    int first_, last_;
    int& End(TextPatternRangeEndpoint which)
    {
        return which == TextPatternRangeEndpoint_Start ? first_ : last_;
    }
    void Align(TextPatternRangeEndpoint which)
    {
        if (first_ > last_)
        {
            first_ = last_ = End(which);
        }
    }
    WSAccessibleNode Read()
    {
        auto n = owner_->Node();
        if (n.state.password)
        {
            return {};
        }
        first_ = std::clamp(first_, 0, int(n.value.size()));
        last_ = std::clamp(last_, first_, int(n.value.size()));
        return n;
    }
    static int Advance(const std::wstring& text, int& pos, TextUnit unit, int count)
    {
        int moved = 0;
        while (moved != count && (count < 0 ? pos > 0 : pos < int(text.size())))
        {
            if (unit == TextUnit_Document || unit == TextUnit_Page)
            {
                pos = count < 0 ? 0 : int(text.size());
            }
            else
            {
                do
                {
                    pos = int(count < 0 ? WSTextCursor::Previous(text, pos) : WSTextCursor::Next(text, pos));
                    if (!pos || pos == int(text.size()) || unit == TextUnit_Character ||
                        unit == TextUnit_Format)
                    {
                        break;
                    }
                    if (unit == TextUnit_Word ? std::iswspace(text[pos - 1]) != 0 : text[pos - 1] == L'\n')
                    {
                        break;
                    }
                } while (true);
            }
            moved += count < 0 ? -1 : 1;
        }
        return moved;
    }
};

class WSRangeArray final
{
  public:
    static HRESULT Write(SAFEARRAY** output, WSAutomation* owner, int a, int b)
    {
        *output = SafeArrayCreateVector(VT_UNKNOWN, 0, 1);
        if (!*output)
        {
            return E_OUTOFMEMORY;
        }
        auto* range = new WSAutomationText(owner, std::min(a, b), std::max(a, b));
        LONG index = 0;
        auto hr = SafeArrayPutElement(*output, &index, static_cast<ITextRangeProvider*>(range));
        range->Release();
        return hr;
    }
};

HRESULT WSAutomation::GetSelection(SAFEARRAY** result)
{
    auto n = Node();
    if (!n.id)
    {
        *result = nullptr;
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    if (n.role != WSAccessibleRole::Edit)
    {
        auto child =
            n.row < 0 ? nullptr
                      : Make(tree_->Child(id_, size_t(n.row) * std::max(n.columns, 1) + std::max(0, n.column)));
        *result = SafeArrayCreateVector(VT_UNKNOWN, 0, child ? 1 : 0);
        if (child)
        {
            LONG index = 0;
            if (*result)
            {
                SafeArrayPutElement(*result, &index, static_cast<IRawElementProviderSimple*>(child));
            }
            child->Release();
        }
        return *result ? S_OK : E_OUTOFMEMORY;
    }
    return WSRangeArray::Write(result, this, int(n.anchor), int(n.caret));
}

HRESULT WSAutomation::GetVisibleRanges(SAFEARRAY** result)
{
    auto visible = tree_->VisibleText(id_);
    return WSRangeArray::Write(result, this, visible.first, visible.second);
}

HRESULT WSAutomation::RangeFromPoint(UiaPoint point, ITextRangeProvider** result)
{
    int position = tree_->TextOffset(id_, int(point.x), int(point.y));
    *result = new WSAutomationText(this, position, position);
    return S_OK;
}

HRESULT WSAutomation::get_DocumentRange(ITextRangeProvider** result)
{
    *result = new WSAutomationText(this, 0, int(Node().value.size()));
    return S_OK;
}

#endif
