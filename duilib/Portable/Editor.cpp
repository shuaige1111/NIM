#include "Document.h"
#include <cwctype>

// 光标和选区使用字符下标。输入法只在提交后修改文本，密码不复制到剪贴板。
void NimNode::Edit(const NimInput& event, const std::function<void(const std::wstring&)>& copy)
{
    using Key = NimInput::Key;
    int size = int(text.size());
    caret = std::clamp(caret, 0, size);
    anchor = std::clamp(anchor, 0, size);
    int first = std::min(caret, anchor), last = std::max(caret, anchor);
    auto move = [&](int pos)
    {
        caret = std::clamp(pos, 0, size);
        if (!event.shift)
        {
            anchor = caret;
        }
    };
    if (event.ctrl && event.key == Key::A)
    {
        anchor = 0;
        caret = size;
        return;
    }
    if (event.ctrl && (event.key == Key::C || event.key == Key::X))
    {
        if (password || first == last)
        {
            return;
        }
        if (copy)
        {
            copy(text.substr(first, last - first));
        }
        if (event.key == Key::C)
        {
            return;
        }
    }
    if (event.key == Key::Left)
    {
        return move(!event.shift && first != last ? first : caret - 1);
    }
    if (event.key == Key::Right)
    {
        return move(!event.shift && first != last ? last : caret + 1);
    }
    if (event.key == Key::Home)
    {
        return move(0);
    }
    if (event.key == Key::End)
    {
        return move(size);
    }
    if (readonly)
    {
        return;
    }
    if (event.ctrl && event.key == Key::Z && !password)
    {
        if (!undo)
        {
            return;
        }
        text.swap(*undo);
        anchor = caret = int(text.size());
        return;
    }
    std::wstring add;
    if (event.key == Key::Back)
    {
        if (first == last && first > 0)
        {
            --first;
        }
    }
    else if (event.key == Key::Delete)
    {
        if (first == last && last < size)
        {
            ++last;
        }
    }
    else if (!(event.key == Key::X && event.ctrl))
    {
        const int limit = tag == "WSDate" ? (Get("clock") == "0" ? 10 : 19) : Number("limit", 65535);
        for (auto ch : event.text)
        {
            if (ch < 32 || ch == 127 || (Get("number") == "true" && (ch < L'0' || ch > L'9')))
            {
                continue;
            }
            if (tag == "WSDate" && !std::iswdigit(ch) && ch != L'-' && ch != L':' && ch != L' ')
            {
                continue;
            }
            if (size - (last - first) + int(add.size()) >= limit)
            {
                break;
            }
            add += ch;
        }
        if (add.empty())
        {
            return;
        }
    }
    if (!password)
    {
        undo = text;
    }
    text.replace(first, last - first, add);
    caret = anchor = first + int(add.size());
}

void NimNode::MoveCaret(NimCanvas& painter, int x, bool extend)
{
    const auto value = password ? std::wstring(text.size(), L'●') : text;
    const int pos = x - rect.x - 6 + offset;
    int lo = 0, hi = value.size();
    while (lo < hi)
    {
        int mid = (lo + hi) / 2;
        int after = painter.Width(value.substr(0, mid + 1));
        int before = painter.Width(value.substr(0, mid));
        if (pos < (before + after) / 2)
        {
            hi = mid;
        }
        else
        {
            lo = mid + 1;
        }
    }
    caret = lo;
    if (!extend)
    {
        anchor = lo;
    }
}

void NimNode::PaintEdit(NimCanvas& painter, bool focused, int font, uint32_t ink)
{
    auto r = rect.Inset(6, 2);
    if (Get("multiline") == "true")
    {
        maxY = painter.Paragraph(r.Inset(6, 6), text, ink, scrollY);
        scrollY = std::clamp(scrollY, 0, maxY);
        return;
    }
    const auto value = password ? std::wstring(text.size(), L'●') : text;
    auto advance = [&](int i)
    {
        return painter.Width(value.substr(0, i), font);
    };
    const int x = advance(caret);
    const int end = advance(anchor);
    if (focused)
    {
        offset = std::max(0, std::max(x - r.w + 3, std::min(x, offset)));
    }
    else
    {
        offset = 0;
    }
    painter.Save(r);
    if (focused && caret != anchor)
    {
        painter.Fill({r.x + std::min(x, end) - offset, r.y, std::abs(x - end), r.h}, 0xff265b70);
    }
    if (text.empty())
    {
        painter.Text(r, NimResources::Wide(Get("prompttext")), 0xff889fb9, font);
    }
    else
    {
        painter.Text({r.x - offset, r.y, std::max(r.w, painter.Width(value, font) + 4), r.h}, value, ink, font);
    }
    if (focused && !readonly)
    {
        painter.Fill({r.x + x - offset, r.y + 3, 1, r.h - 6}, 0xff77e7d4);
    }
    painter.Restore();
}
