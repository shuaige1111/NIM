#include "WSText.h"
#include <deque>

class WSCharacters final
{
  public:
    static bool Low(wchar_t ch)
    {
        return ch >= 0xdc00 && ch <= 0xdfff;
    }
    static bool High(wchar_t ch)
    {
        return ch >= 0xd800 && ch <= 0xdbff;
    }
    static bool Combining(wchar_t ch)
    {
        return (ch >= 0x300 && ch <= 0x36f) || (ch >= 0xfe00 && ch <= 0xfe0f) ||
               (ch >= 0x1ab0 && ch <= 0x1aff) || (ch >= 0x20d0 && ch <= 0x20ff);
    }
};

void WSTextCursor::Move(size_t at, bool extend)
{
    caret = at;
    if (!extend)
    {
        anchor = at;
    }
}

void WSTextCursor::SelectAll(size_t size)
{
    caret = size;
    anchor = 0;
}

size_t WSTextCursor::Next(std::wstring_view text, size_t index)
{
    if (index >= text.size())
    {
        return text.size();
    }
    do
    {
        if (WSCharacters::High(text[index]) && index + 1 < text.size() && WSCharacters::Low(text[index + 1]))
        {
            ++index;
        }
        ++index;
        while (index < text.size() && WSCharacters::Combining(text[index]))
        {
            ++index;
        }
        if (index + 1 >= text.size() || text[index] != 0x200d)
        {
            break;
        }
        ++index;
    } while (index < text.size());
    return index;
}

size_t WSTextCursor::Previous(std::wstring_view text, size_t index)
{
    index = std::min(index, text.size());
    while (index)
    {
        --index;
        while (index && WSCharacters::Combining(text[index]))
        {
            --index;
        }
        if (index && WSCharacters::Low(text[index]) && WSCharacters::High(text[index - 1]))
        {
            --index;
        }
        if (!index || text[index - 1] != 0x200d)
        {
            break;
        }
        --index;
    }
    return index;
}

class WSUndoStack final
{
  public:
    struct Change
    {
        size_t at = 0;
        std::wstring before, after;
        WSTextCursor from, to;
    };
    std::deque<Change> undo, redo;
    size_t units = 0;
    static size_t Length(const Change& change)
    {
        return change.before.size() + change.after.size();
    }
    void Record(Change change)
    {
        for (const auto& item : redo)
        {
            units -= Length(item);
        }
        redo.clear();
        units += Length(change);
        undo.push_back(std::move(change));
        while (undo.size() > 1 && (undo.size() > 128 || units > 2097152))
        {
            units -= Length(undo.front());
            undo.pop_front();
        }
    }
};

WSTextDocument::WSTextDocument() = default;
WSTextDocument::~WSTextDocument() = default;

void WSTextDocument::Reset(size_t position)
{
    cursor.Move(position);
    history_.reset();
}

// 只记录实际替换区间，编辑大段 XML 时不为每次按键复制整份文档。
bool WSTextDocument::Replace(std::wstring& text, const std::wstring& insert, size_t limit)
{
    cursor.caret = std::min(cursor.caret, text.size());
    cursor.anchor = std::min(cursor.anchor, text.size());
    auto start = cursor.First(), count = cursor.Last() - start;
    if ((!count && insert.empty()) || insert.size() > limit || text.size() - count > limit - insert.size())
    {
        return false;
    }
    WSUndoStack::Change change{start, text.substr(start, count), insert, cursor, {}};
    if (change.before == insert)
    {
        cursor.Move(start + insert.size());
        return false;
    }
    if (!history_)
    {
        history_ = std::make_unique<WSUndoStack>();
    }
    text.replace(start, count, insert);
    cursor.Move(start + insert.size());
    change.to = cursor;
    history_->Record(std::move(change));
    return true;
}

bool WSTextDocument::Restore(std::wstring& text, bool redo)
{
    if (!history_)
    {
        return false;
    }
    auto& source = redo ? history_->redo : history_->undo;
    auto& dest = redo ? history_->undo : history_->redo;
    if (source.empty())
    {
        return false;
    }
    auto& entry = source.back();
    const auto& old = redo ? entry.before : entry.after;
    if (entry.at > text.size() || text.compare(entry.at, old.size(), old) != 0)
    {
        Reset(text.size());
        return false;
    }
    text.replace(entry.at, old.size(), redo ? entry.after : entry.before);
    cursor = redo ? entry.to : entry.from;
    dest.push_back(std::move(entry));
    source.pop_back();
    return true;
}

bool WSTextDocument::Edit(std::wstring& text, const WSInput& e, size_t limit,
                          const std::function<void(const std::wstring&)>& copy)
{
    using K = WSInput::Key;
    cursor.caret = std::min(cursor.caret, text.size());
    cursor.anchor = std::min(cursor.anchor, text.size());
    const bool selected = cursor.caret != cursor.anchor;
    switch (e.key)
    {
    case K::Undo:
    case K::Redo:
        return Restore(text, e.key == K::Redo);
    case K::SelectAll:
        cursor.SelectAll(text.size());
        return false;
    case K::Copy:
    case K::Cut:
        if (copy)
        {
            copy(selected ? text.substr(cursor.First(), cursor.Last() - cursor.First()) : text);
            if (e.key == K::Cut && selected)
            {
                return Replace(text, L"", limit);
            }
        }
        return false;
    case K::Left:
        cursor.Move(!e.shift && selected ? cursor.First() : WSTextCursor::Previous(text, cursor.caret),
                    e.shift);
        return false;
    case K::Right:
        cursor.Move(!e.shift && selected ? cursor.Last() : WSTextCursor::Next(text, cursor.caret), e.shift);
        return false;
    case K::Home:
    case K::End:
        cursor.Move(e.key == K::Home ? 0 : text.size(), e.shift);
        return false;
    case K::Back:
    case K::Delete:
        if (!selected)
        {
            cursor.anchor = e.key == K::Back ? WSTextCursor::Previous(text, cursor.caret)
                                             : WSTextCursor::Next(text, cursor.caret);
        }
        return Replace(text, L"", limit);
    default:
        break;
    }
    return !e.text.empty() && Replace(text, WSInputMethod::Normalize(e.text, false), limit);
}

class WSTextLayout::Impl
{
  public:
    std::vector<std::pair<int, size_t>> stops;
    int origin = 0;
    int scroll = 0;
    int font = 0;
    int reference = 0;
    std::wstring previous;
};

WSTextLayout::WSTextLayout() : impl_(std::make_unique<Impl>())
{
}

WSTextLayout::~WSTextLayout() = default;

int WSTextLayout::Advance(wchar_t ch, int column)
{
    return ch == L'\t' ? 4 - column % 4 : ch < 128 ? 1 : 2;
}

int WSTextLayout::ScreenX(size_t position) const
{
    const auto& stops = impl_->stops;
    const auto found = std::lower_bound(stops.begin(), stops.end(), position,
                                        [](const auto& stop, size_t at)
                                        {
                                            return stop.second < at;
                                        });
    if (stops.empty())
    {
        return impl_->origin;
    }
    return impl_->origin + (found == stops.end() ? stops.back().first : found->first);
}

size_t WSTextLayout::Hit(int x) const
{
    const auto& stops = impl_->stops;
    int value = x - impl_->origin;
    auto next = std::lower_bound(stops.begin(), stops.end(), value,
                                 [](const auto& point, int pos)
                                 {
                                     return point.first < pos;
                                 });
    if (next == stops.end())
    {
        return stops.empty() ? 0 : stops.back().second;
    }
    if (next != stops.begin() && value - (next - 1)->first < next->first - value)
    {
        --next;
    }
    return next->second;
}

NimRect WSTextLayout::Draw(NimCanvas& canvas, NimRect field, const std::wstring& text,
                           const WSTextCursor& cursor, const WSTheme& theme, bool focused, uint32_t color)
{
    if (field.w <= 0 || field.h <= 0)
    {
        return {};
    }
    auto& layout = *impl_;
    auto& stops = layout.stops;
    const auto reference = canvas.Width(L"M汉", theme.font);
    if (stops.empty() || layout.font != theme.font || layout.reference != reference || layout.previous != text)
    {
        layout.reference = reference;
        layout.previous = text;
        layout.font = theme.font;
        stops.clear();
        stops.emplace_back(0, 0);
        std::map<std::wstring, int> widths;
        int x = 0;
        for (size_t i = 0; i < text.size();)
        {
            auto end = WSTextCursor::Next(text, i);
            auto glyph = text.substr(i, end - i);
            auto it = widths.find(glyph);
            if (it == widths.end())
            {
                it = widths.emplace(glyph, std::max(0, canvas.Width(glyph, theme.font))).first;
            }
            // 短文本用前缀实测，保留字距调整。长文本复用字形宽度，避免逐次测量整个前缀。
            x = end <= 128 ? canvas.Width(text.substr(0, end), theme.font) : x + it->second;
            stops.emplace_back(x, end);
            i = end;
        }
    }
    auto offset = [&](size_t position)
    {
        auto it = std::lower_bound(stops.begin(), stops.end(), position,
                                   [](const auto& item, size_t pos)
                                   {
                                       return item.second < pos;
                                   });
        return it == stops.end() ? stops.back().first : it->first;
    };
    const int caret = offset(cursor.caret);
    layout.scroll =
        focused ? std::clamp(layout.scroll, std::max(0, caret - std::max(1, field.w - 3)), caret) : 0;
    layout.origin = field.x - layout.scroll;
    canvas.Save(field);
    if (focused && cursor.anchor != cursor.caret)
    {
        int begin = offset(cursor.First());
        canvas.Fill({layout.origin + begin, field.y, offset(cursor.Last()) - begin, field.h}, theme.tint);
    }
    if (!text.empty())
    {
        canvas.Text(
            {layout.origin, field.y, std::max(field.w + layout.scroll, stops.back().first + 12), field.h}, text,
            color, theme.font);
    }
    NimRect rect{layout.origin + caret, field.y + 2, 1, std::max(1, field.h - 4)};
    if (focused)
    {
        canvas.Fill(rect, theme.accent);
    }
    canvas.Restore();
    return rect;
}

NimRect WSInputMethod::Caret(const WSWidget& widget)
{
    auto r = widget.InputCaret();
    return r.h > 0 ? r : widget.Bounds().Inset(6, 2);
}

std::wstring WSInputMethod::Normalize(const std::wstring& value, bool multiline)
{
    std::wstring result;
    result.reserve(value.size());
    for (size_t i = 0; i < value.size(); ++i)
    {
        wchar_t c = value[i];
        if (c == L'\r')
        {
            if (i + 1 < value.size() && value[i + 1] == L'\n')
            {
                ++i;
            }
            c = L'\n';
        }
        if (!multiline && (c == L'\n' || c == L'\t'))
        {
            c = L' ';
        }
        if (c)
        {
            result.push_back(c);
        }
    }
    return result;
}
