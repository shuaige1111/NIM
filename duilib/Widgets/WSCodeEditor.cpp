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
    text = std::move(value);
    text.erase(std::remove(text.begin(), text.end(), L'\r'), text.end());
    undo_.clear();
    redo_.clear();
    first_ = horizontal_ = 0;
    caret_ = anchor_ = 0;
    Index();
    InvalidatePaint(bounds_);
}

void WSCodeEditor::Index()
{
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
    for (size_t i = start; i < end; ++i)
    {
        col += text[i] == L'\t' ? 4 - col % 4 : text[i] < 128 ? 1 : 2;
    }
    return col;
}

size_t WSCodeEditor::Offset(int row, int target) const
{
    size_t i = starts_[row];
    int col = 0;
    while (i < End(row) && col < target)
    {
        col += text[i] == L'\t' ? 4 - col % 4 : text[i] < 128 ? 1 : 2;
        ++i;
    }
    return i;
}

void WSCodeEditor::Reveal()
{
    int row = Row(caret_);
    first_ = std::clamp(first_, std::max(0, row - Page() + 1), row);
    int col = Columns(starts_[row], caret_);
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
    auto match = text.find(query, caret_);
    if (match == std::wstring::npos)
    {
        match = text.find(query);
    }
    if (match == std::wstring::npos)
    {
        return false;
    }
    anchor_ = match;
    caret_ = match + query.size();
    Reveal();
    return true;
}

void WSCodeEditor::Replace(const std::wstring& value)
{
    auto start = std::min(anchor_, caret_);
    auto count = std::max(anchor_, caret_) - start;
    if (text.size() - count + value.size() > size_t(std::max(1, Integer(L"maxlength", 1048576))))
    {
        return;
    }
    undo_.push_back({text, caret_, anchor_});
    const size_t limit = std::min<size_t>(64, 1 + 2097152 / (text.size() + 1));
    if (undo_.size() > limit)
    {
        undo_.erase(undo_.begin(), undo_.end() - limit);
    }
    redo_.clear();
    text.replace(start, count, value);
    anchor_ = caret_ = start + value.size();
    Index();
    Reveal();
    Emit(L"change", Row(caret_), text);
}

bool WSCodeEditor::Restore(std::vector<Snapshot>& from, std::vector<Snapshot>& to)
{
    if (from.empty() || !AcceptsText())
    {
        return false;
    }
    to.push_back({std::move(text), caret_, anchor_});
    text = std::move(from.back().value);
    caret_ = from.back().caret;
    anchor_ = from.back().anchor;
    from.pop_back();
    Index();
    Reveal();
    Publish({L"change", Row(caret_), -1, text});
    return true;
}

bool WSCodeEditor::Undo()
{
    return Restore(undo_, redo_);
}

bool WSCodeEditor::Redo()
{
    return Restore(redo_, undo_);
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
    if (row == Row(caret_))
    {
        p.Fill({bounds_.x + 46, y, bounds_.w - 46, h}, theme.panel);
    }
    Label(p, {bounds_.x, y, 38, h}, std::to_wstring(row + 1), theme.muted, 2);
    p.Save({bounds_.x + 46, y, bounds_.w - 46, h});
    auto left = std::max(start, std::min(anchor_, caret_));
    auto right = std::min(end, std::max(anchor_, caret_));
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
        for (size_t j = begin; j < i; ++j)
        {
            int width = text[j] == L'\t' ? 4 - column % 4 : text[j] < 128 ? 1 : 2;
            int px = origin + column * advance_;
            if (!std::iswspace(text[j]) && px + width * advance_ > bounds_.x + 46 && px < bounds_.Right())
            {
                Label(p, {px, y, width * advance_, h}, text.substr(j, 1), ink, 1);
            }
            column += width;
        }
    }
    if (focused_ && row == Row(caret_))
    {
        p.Fill({x(caret_), y + 3, 2, h - 6}, theme.accent);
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
        caret_ = Offset(row, horizontal_ + (e.x - bounds_.x - 50 + advance_ / 2) / advance_);
        if (e.Click() && !e.shift)
        {
            anchor_ = caret_;
        }
        if (e.type == WSType::Double)
        {
            anchor_ = starts_[row];
            caret_ = End(row);
        }
        dragging_ = true;
        Reveal();
        return true;
    }
    if (e.type != WSType::Key)
    {
        return false;
    }
    const int row = Row(caret_);
    if (e.key == WSKey::SelectAll)
    {
        anchor_ = 0;
        caret_ = text.size();
        Reveal();
        return true;
    }
    if (e.key == WSKey::Copy && copy)
    {
        auto first = std::min(caret_, anchor_);
        copy(anchor_ == caret_ ? text.substr(starts_[row], End(row) - starts_[row])
                               : text.substr(first, std::max(caret_, anchor_) - first));
        return true;
    }
    switch (e.key)
    {
    case WSKey::Left:
        caret_ -= caret_ > 0;
        break;
    case WSKey::Right:
        caret_ += caret_ < text.size();
        break;
    case WSKey::Home:
        caret_ = starts_[row];
        break;
    case WSKey::End:
        caret_ = End(row);
        break;
    case WSKey::Up:
    case WSKey::Down:
        caret_ = Offset(std::clamp(row + (e.key == WSKey::Up ? -1 : 1), 0, int(starts_.size()) - 1),
                        Columns(starts_[row], caret_));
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
            if (caret_ == anchor_)
            {
                if (e.key == WSKey::Back && caret_)
                {
                    --anchor_;
                }
                else if (e.key == WSKey::Delete && caret_ < text.size())
                {
                    ++anchor_;
                }
            }
            if (anchor_ != caret_)
            {
                Replace(L"");
            }
            return true;
        }
        if (e.key == WSKey::Enter)
        {
            auto start = starts_[row];
            size_t end = start;
            while (end < caret_ && (text[end] == L' ' || text[end] == L'\t'))
            {
                ++end;
            }
            Replace(L"\n" + text.substr(start, end - start));
            return true;
        }
        if (!e.text.empty())
        {
            auto value = e.text;
            value.erase(std::remove(value.begin(), value.end(), L'\r'), value.end());
            Replace(value);
            return true;
        }
        return false;
    }
    if (!e.shift)
    {
        anchor_ = caret_;
    }
    Reveal();
    return true;
}
