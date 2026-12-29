#include "WSDocuments.h"
#include <cwctype>

void WSCodeEditor::Load()
{
    SetText(text);
}

bool WSCodeEditor::UpdateProperty(const std::wstring& key, const std::wstring& value)
{
    if (key == L"text")
    {
        SetText(value);
    }
    return key == L"text" || key == L"readonly";
}

void WSCodeEditor::SetText(std::wstring value)
{
    text = WSInputMethod::Normalize(value, true);
    document_.Reset();
    first_ = horizontal_ = 0;
    Index();
    InvalidatePaint(bounds_);
}

void WSCodeEditor::Index()
{
    props_[L"text"] = text;
    starts_.assign(1, 0);
    for (size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == L'\n')
        {
            starts_.push_back(i + 1);
        }
    }
}

int WSCodeEditor::Row(size_t pos) const
{
    return int(std::upper_bound(starts_.begin(), starts_.end(), pos) - starts_.begin()) - 1;
}

int WSCodeEditor::Page() const
{
    return std::max(1, bounds_.h / std::max(1, theme.font + 9));
}

size_t WSCodeEditor::End(int row) const
{
    return row + 1 < int(starts_.size()) ? starts_[row + 1] - 1 : text.size();
}

// 中文占两格，制表符补到下一个四格边界。点击和绘制使用同一套列宽。
int WSCodeEditor::Columns(size_t start, size_t end) const
{
    int col = 0;
    for (size_t i = start; i < end; i = WSTextCursor::Next(text, i))
    {
        col += WSTextLayout::Advance(text[i], col);
    }
    return col;
}

size_t WSCodeEditor::Offset(int row, int target) const
{
    size_t i = starts_[row];
    int col = 0;
    while (i < End(row) && col < target)
    {
        col += WSTextLayout::Advance(text[i], col);
        i = WSTextCursor::Next(text, i);
    }
    return i;
}

void WSCodeEditor::Reveal()
{
    int row = Row(document_.cursor.caret);
    first_ = std::clamp(first_, std::max(0, row - Page() + 1), row);
    int col = Columns(starts_[row], document_.cursor.caret);
    int visible = std::max(1, (bounds_.w - 58) / advance_);
    horizontal_ = std::clamp(horizontal_, std::max(0, col - visible + 1), col);
    InvalidatePaint(bounds_);
}

bool WSCodeEditor::Find(const std::wstring& query)
{
    if (query.empty())
    {
        return false;
    }
    auto match = text.find(query, document_.cursor.caret);
    if (match == std::wstring::npos)
    {
        match = text.find(query);
    }
    if (match == std::wstring::npos)
    {
        return false;
    }
    document_.cursor.anchor = match;
    document_.cursor.caret = match + query.size();
    Reveal();
    return true;
}

void WSCodeEditor::Replace(const std::wstring& value)
{
    if (!document_.Replace(text, WSInputMethod::Normalize(value, true),
                           size_t(std::max(1, Integer(L"maxlength", 1048576)))))
    {
        return;
    }
    Index();
    Reveal();
    Emit(L"change", Row(document_.cursor.caret), text);
}

bool WSCodeEditor::Restore(bool redo)
{
    if (!AcceptsText() || !document_.Restore(text, redo))
    {
        return false;
    }
    Index();
    Reveal();
    Publish({L"change", Row(document_.cursor.caret), -1, text});
    return true;
}

bool WSCodeEditor::Undo()
{
    return Restore(false);
}

bool WSCodeEditor::Redo()
{
    return Restore(true);
}

void WSCodeEditor::DrawLine(NimCanvas& p, int row, int y)
{
    static const std::set<std::wstring> keywords = {
        L"if",  L"else", L"for",    L"while",  L"class", L"auto",  L"const",  L"void",
        L"int", L"bool", L"return", L"double", L"true",  L"false", L"public", L"private"};
    const int h = theme.font + 9;
    const int origin = bounds_.x + 50 - horizontal_ * advance_;
    size_t start = starts_[row], end = End(row);
    auto x = [&](size_t pos)
    {
        return origin + advance_ * Columns(start, pos);
    };
    if (row == Row(document_.cursor.caret))
    {
        p.Fill({bounds_.x + 46, y, bounds_.w - 46, h}, theme.panel);
    }
    Label(p, {bounds_.x, y, 38, h}, std::to_wstring(row + 1), theme.muted, 2);
    p.Save({bounds_.x + 46, y, bounds_.w - 46, h});
    auto left = std::max(start, std::min(document_.cursor.anchor, document_.cursor.caret));
    auto right = std::min(end, std::max(document_.cursor.anchor, document_.cursor.caret));
    if (left < right)
    {
        p.Fill({x(left), y, x(right) - x(left), h}, theme.tint);
    }
    size_t i = start;
    int column = 0;
    while (i < end && origin + column * advance_ < bounds_.Right())
    {
        auto begin = i;
        auto ink = theme.ink;
        if (text[i] == L'/' && i + 1 < end && text[i + 1] == L'/')
        {
            ink = theme.muted;
            i = end;
        }
        else if (text[i] == L'"' || text[i] == L'\'')
        {
            ink = theme.warning;
            wchar_t quote = text[i++];
            while (i < end)
            {
                wchar_t c = text[i++];
                if (c == quote)
                {
                    break;
                }
                if (c == L'\\' && i < end)
                {
                    ++i;
                }
            }
        }
        else if (std::iswalnum(text[i]) || text[i] == L'_')
        {
            while (i < end && (std::iswalnum(text[i]) || text[i] == L'_'))
            {
                ++i;
            }
            if (keywords.count(text.substr(begin, i - begin)))
            {
                ink = theme.accent;
            }
            else if (std::iswdigit(text[begin]))
            {
                ink = theme.warning;
            }
        }
        else
        {
            ++i;
        }
        for (size_t j = begin; j < i;)
        {
            int width = WSTextLayout::Advance(text[j], column);
            size_t next = WSTextCursor::Next(text, j);
            i = std::max(i, next);
            int px = origin + column * advance_;
            if (!std::iswspace(text[j]) && px + width * advance_ > bounds_.x + 46 && px < bounds_.Right())
            {
                Label(p, {px, y, width * advance_, h}, text.substr(j, next - j), ink, 1);
            }
            j = next;
            column += width;
        }
    }
    if (focused_ && row == Row(document_.cursor.caret))
    {
        inputCaret_ = {x(document_.cursor.caret), y + 3, 2, h - 6};
        p.Fill(inputCaret_, theme.accent);
    }
    p.Restore();
}

void WSCodeEditor::Draw(NimCanvas& p)
{
    if (bounds_.w <= 52)
    {
        return;
    }
    advance_ = std::max(theme.font / 2 + 2, p.Width(L"W", theme.font));
    p.Fill({bounds_.x, bounds_.y, 44, bounds_.h}, theme.panel);
    for (int i = first_; i < int(starts_.size()) && i <= first_ + Page(); ++i)
    {
        DrawLine(p, i, bounds_.y + (i - first_) * (theme.font + 9));
    }
}

bool WSCodeEditor::Handle(const WSInput& e)
{
    if (e.type == WSType::Release || e.type == WSType::Cancel || e.type == WSType::Blur)
    {
        dragging_ = false;
        return false;
    }
    if (e.type == WSType::Wheel)
    {
        if (e.shift)
        {
            horizontal_ = std::clamp(horizontal_ + e.delta * 3, 0, int(text.size()) * 2);
        }
        else
        {
            first_ = std::clamp(first_ + e.delta * 3, 0, std::max(0, int(starts_.size()) - Page()));
        }
        return true;
    }
    if (e.Click() || (dragging_ && e.type == WSType::Move))
    {
        auto row = std::clamp(first_ + (e.y - bounds_.y) / (theme.font + 9), 0, int(starts_.size()) - 1);
        document_.cursor.caret = Offset(row, horizontal_ + (e.x - bounds_.x - 50 + advance_ / 2) / advance_);
        if (e.Click() && !e.shift)
        {
            document_.cursor.anchor = document_.cursor.caret;
        }
        if (e.type == WSType::Double)
        {
            document_.cursor.anchor = starts_[row];
            document_.cursor.caret = End(row);
        }
        dragging_ = true;
        Reveal();
        return true;
    }
    if (e.type != WSType::Key)
    {
        return false;
    }
    const int row = Row(document_.cursor.caret);
    if (e.key == WSKey::SelectAll)
    {
        document_.cursor.anchor = 0;
        document_.cursor.caret = text.size();
        Reveal();
        return true;
    }
    if ((e.key == WSKey::Copy || e.key == WSKey::Cut) && copy)
    {
        auto first = std::min(document_.cursor.caret, document_.cursor.anchor);
        copy(document_.cursor.anchor == document_.cursor.caret
                 ? text.substr(starts_[row], End(row) - starts_[row])
                 : text.substr(first, std::max(document_.cursor.caret, document_.cursor.anchor) - first));
        if (e.key == WSKey::Cut && AcceptsText() && document_.cursor.caret != document_.cursor.anchor)
        {
            Replace(L"");
        }
        return true;
    }
    switch (e.key)
    {
    case WSKey::Left:
        document_.cursor.caret = !e.shift && document_.cursor.caret != document_.cursor.anchor
                                     ? std::min(document_.cursor.caret, document_.cursor.anchor)
                                     : WSTextCursor::Previous(text, document_.cursor.caret);
        break;
    case WSKey::Right:
        document_.cursor.caret = !e.shift && document_.cursor.caret != document_.cursor.anchor
                                     ? std::max(document_.cursor.caret, document_.cursor.anchor)
                                     : WSTextCursor::Next(text, document_.cursor.caret);
        break;
    case WSKey::Home:
        document_.cursor.caret = starts_[row];
        break;
    case WSKey::End:
        document_.cursor.caret = End(row);
        break;
    case WSKey::Up:
    case WSKey::Down:
        document_.cursor.caret =
            Offset(std::clamp(row + (e.key == WSKey::Up ? -1 : 1), 0, int(starts_.size()) - 1),
                   Columns(starts_[row], document_.cursor.caret));
        break;
    default:
        if (!AcceptsText())
        {
            return false;
        }
        if (e.key == WSKey::Undo || e.key == WSKey::Redo)
        {
            return e.key == WSKey::Undo ? Undo() : Redo();
        }
        if (e.key == WSKey::Back || e.key == WSKey::Delete)
        {
            if (document_.cursor.caret == document_.cursor.anchor)
            {
                if (e.key == WSKey::Back && document_.cursor.caret)
                {
                    document_.cursor.anchor = WSTextCursor::Previous(text, document_.cursor.caret);
                }
                else if (e.key == WSKey::Delete && document_.cursor.caret < text.size())
                {
                    document_.cursor.anchor = WSTextCursor::Next(text, document_.cursor.caret);
                }
            }
            if (document_.cursor.anchor != document_.cursor.caret)
            {
                Replace(L"");
            }
            return true;
        }
        if (e.key == WSKey::Enter)
        {
            auto start = starts_[row];
            size_t end = start;
            while (end < document_.cursor.caret && (text[end] == L' ' || text[end] == L'\t'))
            {
                ++end;
            }
            Replace(L"\n" + text.substr(start, end - start));
            return true;
        }
        if (!e.text.empty())
        {
            Replace(e.text);
            return true;
        }
        return false;
    }
    if (!e.shift)
    {
        document_.cursor.anchor = document_.cursor.caret;
    }
    Reveal();
    return true;
}
