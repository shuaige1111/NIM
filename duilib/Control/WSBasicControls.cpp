#include "duilib/UIlib.h"
#include <filesystem>
#include <sstream>
#include <algorithm>

int NimUi::Scale(int pixels)
{
    return ui::DpiManager::GetInstance()->ScaleInt(pixels);
}

void WSEdit::SetAttribute(const std::wstring& key, const std::wstring& value)
{
    if (key == L"limit")
    {
        SetLimitText(static_cast<int>(std::wcstol(value.c_str(), nullptr, 10)));
    }
    else
    {
        ui::RichEdit::SetAttribute(key, value);
    }
}

void WSViewport::SetAttribute(const std::wstring& key, const std::wstring& value)
{
    if (key != L"direction")
    {
        ui::ScrollableBox::SetAttribute(key, value);
    }
}

void WSViewport::Reset()
{
    SetScrollPos({0, 0});
    // 旧控件先从查找表移除，等当前点击回调结束后再销毁。
    if (auto* window = GetWindow())
    {
        for (int i = 0; i < GetCount(); ++i)
        {
            NimUi::Visit(GetItemAt(i),
                         [window](ui::Control* item)
                         {
                             window->ReapObjects(item);
                         });
        }
    }
    SetDelayedDestroy(true);
    RemoveAll();
}

WSSelect::WSSelect()
{
    GetListBox()->SetAutoDestroy(true);
    GetListBox()->SetDelayedDestroy(false);
    if (ui::GlobalManager::HasTextColor(L"bar"))
    {
        GetListBox()->SetBkColor(L"bar");
    }
    if (ui::GlobalManager::HasTextColor(L"border"))
    {
        GetListBox()->SetBorderColor(L"border");
    }
    SetDropBoxSize({0, 240});
}

void WSSelect::SetAttribute(const std::wstring& key, const std::wstring& value)
{
    if (key == L"itemclass")
    {
        itemClass_ = value;
    }
    else if (key == L"index")
    {
        Select(static_cast<int>(std::wcstol(value.c_str(), nullptr, 10)));
    }
    else if (key == L"choices")
    {
        std::wistringstream items(value);
        std::wstring item;
        while (std::getline(items, item, L'|'))
        {
            Append(item);
        }
    }
    else
    {
        ui::Combo::SetAttribute(key, value);
    }
}

void WSSelect::Append(const std::wstring& value)
{
    auto item = std::make_unique<ui::ListContainerElement>();
    if (!ui::GlobalManager::GetClassAttributes(itemClass_).empty())
    {
        item->SetClass(itemClass_);
    }
    else
    {
        item->SetFixedHeight(29);
    }
    item->SetText(value);
    if (Add(item.get()))
    {
        item.release();
    }
}

void WSSelect::SetItems(const std::vector<std::wstring>& choices, int selected)
{
    if (Expanded())
    {
        return;
    }
    RemoveAll();
    for (const auto& choice : choices)
    {
        Append(choice);
    }
    Select(selected);
}

void WSSelect::Select(int index)
{
    if (GetCount())
    {
        SelectItem(std::clamp(index, 0, GetCount() - 1));
    }
    Invalidate();
}

bool WSSelect::Choose(const std::wstring& text)
{
    for (int i = 0; i < GetCount(); ++i)
    {
        auto* item = dynamic_cast<ui::ListContainerElement*>(GetItemAt(i));
        if (item && item->GetText() == text)
        {
            Select(i);
            return true;
        }
    }
    return false;
}

void NimUi::Arrow(ui::IRenderContext* dc, ui::UiRect r)
{
    const int x = r.right - Scale(10), y = (r.bottom + r.top) / 2;
    dc->DrawLine({x - Scale(3), y - 1, x, y + 2}, 1, 0xff8ac9cd);
    dc->DrawLine({x, y + 2, x + Scale(3), y - 1}, 1, 0xff8ac9cd);
}

void WSSelect::PaintText(ui::IRenderContext* dc)
{
    auto r = GetPos();
    NimUi::Arrow(dc, r);
    r.left += NimUi::Scale(6);
    r.right -= NimUi::Scale(16);
    if (GetCurSel() >= 0 && GetCurSel() < GetCount())
    {
        dc->DrawText(r, GetText(), 0xffdfebf8, L"small", DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    }
}

std::wstring NimUi::Read(ui::Control* c)
{
    if (auto* v = dynamic_cast<WSEdit*>(c))
    {
        return v->GetText();
    }
    if (auto* v = dynamic_cast<WSSelect*>(c))
    {
        return v->GetCount() ? v->GetText() : L"";
    }
    if (auto* v = dynamic_cast<ui::CheckBox*>(c))
    {
        return v->IsSelected() ? L"1" : L"0";
    }
    if (auto* v = dynamic_cast<ui::Label*>(c))
    {
        return v->GetText();
    }
    return {};
}

void NimUi::Write(ui::Control* c, const std::wstring& value)
{
    if (auto* v = dynamic_cast<WSEdit*>(c))
    {
        if (v->GetText() != value)
        {
            v->SetText(value);
        }
    }
    else if (auto* v = dynamic_cast<WSDate*>(c))
    {
        v->SetDate(value);
    }
    else if (auto* v = dynamic_cast<WSSelect*>(c))
    {
        v->Choose(value);
    }
    else if (auto* v = dynamic_cast<ui::CheckBox*>(c))
    {
        v->Selected(value == L"1", false);
    }
    else if (auto* v = dynamic_cast<ui::Label*>(c))
    {
        v->SetText(value);
    }
}

// 只遍历页面控件，跳过输入框和下拉列表内部的子控件。
void NimUi::Visit(ui::Control* root, const std::function<void(ui::Control*)>& visit)
{
    if (!root)
    {
        return;
    }
    visit(root);
    if (dynamic_cast<WSSelect*>(root) || dynamic_cast<WSEdit*>(root))
    {
        return;
    }
    if (auto* box = dynamic_cast<ui::Box*>(root))
    {
        for (int i = 0; i < box->GetCount(); ++i)
        {
            Visit(box->GetItemAt(i), visit);
        }
    }
}

std::wstring NimUi::Resource(const std::wstring& file)
{
    return (std::filesystem::path(ui::GlobalManager::GetResourcePath()) / file).wstring();
}

WSDate::WSDate()
{
    SetTime(NimUi::LocalTime());
}

void WSDate::SetAttribute(const std::wstring& key, const std::wstring& value)
{
    if (key == L"clock")
    {
        clock_ = value == L"1";
        SetTime(time_);
    }
    else
    {
        ui::Button::SetAttribute(key, value);
    }
}

void WSDate::SetDate(const std::wstring& text)
{
    if (auto value = NimDateTime::Parse(text))
    {
        SetTime(*value);
    }
}

void WSDate::SetTime(NimDateTime value)
{
    if (!value.Valid())
    {
        return;
    }
    time_ = value;
    SetText(value.Format(clock_));
}

void WSDate::PaintText(ui::IRenderContext* dc)
{
    ui::Button::PaintText(dc);
    NimUi::Arrow(dc, GetPos());
}
