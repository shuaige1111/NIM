#include "WSCanvasEditor.h"

void WSCanvasEditor::ArrangeLinear(NimRect area, bool vertical, int gap)
{
    int n = int(visible_.size());
    int length = vertical ? area.h : area.w;
    gap = n > 1 ? std::min(gap, std::max(0, length - n) / (n - 1)) : 0;
    auto fields = Split(Get(L"tracks"));
    std::vector<int> tracks, minimum, maximum;
    int room = length - gap * (n - 1);
    for (size_t index : visible_)
    {
        auto& child = layoutItems_[index];
        std::wstring track = index < fields.size() ? fields[index] : L"*";
        bool weight = track.empty() || track.back() == L'*';
        if (weight && !track.empty())
        {
            track.pop_back();
        }
        int magnitude = int(std::clamp(Parse(track, 1), 1., 32767.));
        tracks.push_back(weight ? -magnitude : magnitude);
        minimum.push_back(vertical ? child.minHeight : child.minWidth);
        maximum.push_back(vertical ? child.maxHeight : child.maxWidth);
        room = std::max(0, room - child.before - child.after);
    }
    auto sizes = WSLayout::Distribute(tracks, minimum, maximum, room);
    int pos = 0;
    for (int i = 0; i < n; ++i)
    {
        auto index = visible_[i];
        pos += layoutItems_[index].before;
        PlaceItem(index, vertical ? NimRect{area.x, area.y + pos, area.w, sizes[i]}
                                  : NimRect{area.x + pos, area.y, sizes[i], area.h});
        pos += sizes[i] + gap + layoutItems_[index].after;
    }
}

// 逐列记录下一个空闲行，跨行跨列时避开已经占用的格子。
void WSCanvasEditor::ArrangeGrid(NimRect area, int gap)
{
    const int cols = std::clamp(Integer(L"columns", 2), 1, 256);
    std::vector<int> next(cols, 0);
    std::vector<NimRect> cells;
    int row = 0, rows = 1;
    for (auto index : visible_)
    {
        const auto& child = layoutItems_[index];
        int w = std::clamp(child.columnSpan, 1, cols), h = std::clamp(child.rowSpan, 1, 256);
        int col = 0;
        for (;;)
        {
            int run = 0, advance = row + 256;
            for (col = 0; col < cols; ++col)
            {
                if (next[col] <= row)
                {
                    if (++run == w)
                    {
                        break;
                    }
                }
                else
                {
                    advance = std::min(advance, next[col]);
                    run = 0;
                }
            }
            if (col < cols)
            {
                col -= w - 1;
                break;
            }
            row = advance;
        }
        cells.push_back({col, row, w, h});
        rows = std::max(rows, row + h);
        std::fill(next.begin() + col, next.begin() + col + w, row + h);
    }
    const int dx = cols > 1 ? std::min(gap, std::max(0, area.w - cols) / (cols - 1)) : 0;
    const int dy = rows > 1 ? std::min(gap, std::max(0, area.h - rows) / (rows - 1)) : 0;
    auto column = [&](int i)
    {
        return int(int64_t(area.w + dx) * i / cols);
    };
    auto line = [&](int i)
    {
        return int(int64_t(area.h + dy) * i / rows);
    };
    for (size_t i = 0; i < cells.size(); ++i)
    {
        auto c = cells[i];
        const int x = column(c.x), y = line(c.y);
        PlaceItem(visible_[i], {area.x + x, area.y + y, column(c.Right()) - x - dx, line(c.Bottom()) - y - dy});
    }
}

void WSCanvasEditor::ArrangeWrap(NimRect area, int gap, bool form)
{
    const int height = std::clamp(Integer(L"flowheight", 36), 1, 32767);
    const int label = std::clamp(Integer(L"labelwidth", 110), 0, std::max(0, area.w - gap));
    int x = 0, y = 0, line = 0;
    if (form)
    {
        // 表单按原始标签和输入项配对，单独隐藏一项时，后面各行不会错位。
        for (size_t i = 0; i < layoutItems_.size() && y < area.h; i += 2)
        {
            const bool left = layoutItems_[i].visible;
            const bool right = i + 1 < layoutItems_.size() && layoutItems_[i + 1].visible;
            if (!left && !right)
            {
                continue;
            }
            const int h = std::min(height, area.h - y);
            if (left)
            {
                PlaceItem(i, {area.x, area.y + y, right ? label : area.w, h});
            }
            if (right)
            {
                const int start = left ? label + gap : 0;
                PlaceItem(i + 1, {area.x + start, area.y + y, area.w - start, h});
            }
            y += height + gap;
        }
        return;
    }
    for (size_t i = 0; i < visible_.size() && y < area.h; ++i)
    {
        auto index = visible_[i];
        const auto& item = layoutItems_[index];
        int w = std::clamp(item.preferred.w, 1, std::max(1, area.w));
        int h = std::max(height, item.preferred.h);
        if (x > 0 && x + w > area.w)
        {
            y += line + gap;
            line = x = 0;
        }
        PlaceItem(index, {area.x + x, area.y + y, w, std::min(h, area.h - y)});
        line = std::max(line, h);
        x += w + gap;
    }
}

// 锚点始终相对设计时的尺寸计算，反复缩放不会累计舍入误差。
void WSCanvasEditor::ArrangeAnchors(NimRect area)
{
    const auto basis = Split(Get(L"basis"), L',');
    auto reference = [&](size_t i, int fallback)
    {
        return i < basis.size() ? int(std::clamp(Parse(basis[i], fallback), 1., 32767.)) : fallback;
    };
    int dx = area.w - reference(0, area.w), dy = area.h - reference(1, area.h);
    for (auto i : visible_)
    {
        auto& item = layoutItems_[i];
        const auto& anchors = item.anchors;
        auto rect = i < slots_.size() ? slots_[i] : item.preferred;
        if (anchors.find(L"right") != std::wstring::npos)
        {
            if (anchors.find(L"left") != std::wstring::npos)
            {
                rect.w += dx;
            }
            else
            {
                rect.x += dx;
            }
        }
        if (anchors.find(L"bottom") != std::wstring::npos)
        {
            if (anchors.find(L"top") != std::wstring::npos)
            {
                rect.h += dy;
            }
            else
            {
                rect.y += dy;
            }
        }
        rect.x = area.x + std::max(0, rect.x);
        rect.y = area.y + std::max(0, rect.y);
        rect.w = std::clamp(rect.w, item.minWidth, item.maxWidth);
        rect.h = std::clamp(rect.h, item.minHeight, item.maxHeight);
        PlaceItem(i, rect);
    }
}
