#include "WSEditor.h"

#include <cwctype>

bool WSEditor::List() const
{
    return tag == L"WSMultiSelect" || tag == L"WSCommandPalette" || tag == L"WSExpressionEdit" ||
           tag == L"WSTagEdit";
}

void WSEditor::Load()
{
    document_.Reset(text.size());
    selecting_ = false;
    props_[L"text"] = text;
    ResetPicker();
    checked.clear();
    for (auto& a : Split(Get(L"checked")))
    {
        auto pos = std::find(items.begin(), items.end(), a);
        if (pos != items.end())
        {
            checked.insert(int(pos - items.begin()));
        }
    }
    Match();
}

bool WSEditor::Valid() const
{
    if (text.empty())
    {
        return !Flag(L"required");
    }
    if ((tag == L"WSDateRangePicker" || tag == L"WSCalendar"))
    {
        if (tag == L"WSCalendar")
        {
            return Date(text);
        }
        auto s = Split(text, L'~');
        return s.size() == 2 && text.back() != L'~' && Date(s[0]) && Date(s[1]) && s[0] <= s[1];
    }
    if (tag == L"WSTimePicker")
    {
        if (text.size() != 5 && text.size() != 8)
        {
            return false;
        }
        for (size_t i = 0; i < text.size(); ++i)
        {
            if (i % 3 == 2)
            {
                if (text[i] != L':')
                {
                    return false;
                }
            }
            else if (text[i] < L'0' || text[i] > L'9')
            {
                return false;
            }
        }
        return std::stoi(text.substr(0, 2)) < 24 && std::stoi(text.substr(3, 2)) < 60 &&
               (text.size() == 5 || std::stoi(text.substr(6)) < 60);
    }
    if (tag == L"WSExpressionEdit")
    {
        int depth = 0;
        for (auto c : text)
        {
            if (c == L'(')
            {
                ++depth;
            }
            if (c == L')' && --depth < 0)
            {
                return false;
            }
        }
        return depth == 0;
    }
    return true;
}

void WSEditor::Match()
{
    first_ = selected = 0;
    matches_.clear();
    for (int i = 0; i < int(items.size()); ++i)
    {
        if (tag == L"WSExpressionEdit" || tag == L"WSTagEdit" ||
            std::search(items[i].begin(), items[i].end(), text.begin(), text.end(),
                        [](wchar_t a, wchar_t b)
                        {
                            return std::towlower(a) == std::towlower(b);
                        }) != items[i].end())
        {
            matches_.push_back(i);
        }
    }
}

void WSEditor::Insert(const std::wstring& s)
{
    const auto limit = size_t(std::clamp(Integer(L"maxlength", 4096), 1, 1000000));
    if (document_.Replace(text, WSInputMethod::Normalize(s, false), limit))
    {
        props_[L"text"] = text;
        Match();
        Emit(L"input", -1, text);
    }
}

void WSEditor::Choose(int index)
{
    if (index < 0 || index >= int(matches_.size()))
    {
        return;
    }
    int i = matches_[index];
    selected = index;
    if (tag == L"WSMultiSelect")
    {
        if (!checked.erase(i))
        {
            checked.insert(i);
        }
        Emit(checked.count(i) ? L"check" : L"uncheck", i, items[i]);
    }
    else if (tag == L"WSExpressionEdit")
    {
        Insert(items[i]);
    }
    else if (tag == L"WSTagEdit")
    {
        auto value = items[i];
        items.erase(items.begin() + i);
        Match();
        Emit(L"remove", i, value);
    }
    else
    {
        Emit(L"command", i, items[i]);
    }
}

void WSEditor::Commit()
{
    if (!Valid())
    {
        Emit(L"invalid", -1, text);
        return;
    }
    if (tag == L"WSTagEdit" && !text.empty())
    {
        if (std::find(items.begin(), items.end(), text) == items.end())
        {
            items.push_back(text);
            Emit(L"add", int(items.size()) - 1, text);
        }
        text.clear();
        document_.Reset();
        props_[L"text"] = text;
        Match();
    }
    else if (tag == L"WSCommandPalette" || tag == L"WSMultiSelect")
    {
        Choose(selected);
    }
    else
    {
        Emit(tag == L"WSSearchBox" ? L"search" : L"commit", -1, text);
    }
}

void WSEditor::Draw(NimCanvas& p)
{
    auto r = bounds_;
    if (List() || ShowPicker())
    {
        r.h = std::min(theme.row, r.h);
    }
    p.Stroke(r, Valid() ? theme.line : theme.error);
    auto placeholder =
        Get(L"placeholder", tag == L"WSTimePicker"                                  ? L"hh:mm:ss"
                            : (tag == L"WSDateRangePicker" || tag == L"WSCalendar") ? L"YYYY-MM-DD~YYYY-MM-DD"
                            : tag == L"WSSearchBox"                                 ? L"搜索"
                                                                                    : L"");
    auto field = r.Inset(6, 2);
    field.w -= 26;
    inputCaret_ =
        line_.Draw(p, field, text, document_.cursor, theme, focused_, Valid() ? theme.ink : theme.error);
    if (text.empty() && !focused_)
    {
        Label(p, field, placeholder, theme.muted);
    }
    if (!text.empty())
    {
        Button(p, {r.Right() - 26, r.y, 26, r.h}, L"×");
    }
    if (ShowPicker())
    {
        if ((tag == L"WSDateRangePicker" || tag == L"WSCalendar"))
        {
            DrawCalendar(p);
        }
        else
        {
            DrawClock(p);
        }
        return;
    }
    if (!List())
    {
        return;
    }
    for (int j = first_; j < int(matches_.size()); ++j)
    {
        int i = matches_[j];
        int y = r.Bottom() + (j - first_) * theme.row;
        if (y >= bounds_.Bottom())
        {
            break;
        }
        NimRect a{r.x, y, r.w, theme.row};
        if (selected == j || a.Has(mouseX_, mouseY_))
        {
            p.Fill(a, theme.tint);
        }
        if (tag == L"WSMultiSelect")
        {
            CheckBox(p, {a.x + 4, a.y, 24, a.h}, checked.count(i) != 0, a.Has(mouseX_, mouseY_));
            Label(p, {a.x + 34, a.y, a.w - 40, a.h}, items[i]);
        }
        else
        {
            Label(p, a.Inset(8, 0), tag == L"WSTagEdit" ? L"×  " + items[i] : items[i]);
        }
    }
}

bool WSEditor::Handle(const WSInput& e)
{
    auto& cursor = document_.cursor;
    if (e.type == WSType::Release || e.type == WSType::Cancel || e.type == WSType::Blur)
    {
        selecting_ = false;
        if (e.type == WSType::Blur)
        {
            cursor.Move(cursor.caret);
        }
        return false;
    }
    if (selecting_ && e.type == WSType::Move)
    {
        cursor.Move(std::min(text.size(), line_.Hit(e.x)), true);
        return true;
    }
    int page = std::max(1, bounds_.h / theme.row - 1);
    if (ShowPicker() && e.y >= bounds_.y + theme.row && (e.Click() || e.type == WSType::Wheel))
    {
        if ((tag == L"WSDateRangePicker" || tag == L"WSCalendar"))
        {
            PickDate(e);
        }
        else
        {
            PickTime(e);
        }
        return true;
    }
    if (e.Click())
    {
        if (List() && e.y >= bounds_.y + theme.row)
        {
            Choose(first_ + (e.y - bounds_.y) / theme.row - 1);
        }
        else if (e.x >= bounds_.Right() - 26)
        {
            cursor.SelectAll(text.size());
            Insert(L"");
        }
        else
        {
            selecting_ = e.type == WSType::Press;
            if (selecting_)
            {
                cursor.Move(std::min(text.size(), line_.Hit(e.x)), e.shift);
            }
            else
            {
                cursor.SelectAll(text.size());
            }
        }
        return true;
    }
    if (e.type == WSType::Wheel && List())
    {
        first_ = std::clamp(first_ + e.delta, 0, std::max(0, int(matches_.size()) - page));
        return true;
    }
    if (e.type != WSType::Key)
    {
        return false;
    }
    switch (e.key)
    {
    case WSKey::Up:
    case WSKey::Down:
        selected =
            std::clamp(selected + (e.key == WSKey::Up ? -1 : 1), 0, std::max(0, int(matches_.size()) - 1));
        first_ = std::clamp(first_, std::max(0, selected - page + 1), selected);
        break;
    case WSKey::Enter:
        ResetPicker();
        Commit();
        break;
    case WSKey::Escape:
        if (text.empty())
        {
            return false;
        }
        cursor.SelectAll(text.size());
        Insert(L"");
        break;
    default:
        if (document_.Edit(text, e, size_t(std::clamp(Integer(L"maxlength", 4096), 1, 1000000)), copy))
        {
            props_[L"text"] = text;
            Match();
            Emit(L"input", -1, text);
        }
        break;
    }
    return true;
}
