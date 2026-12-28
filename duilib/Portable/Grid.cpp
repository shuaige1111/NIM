#include "Grid.h"
#include <algorithm>
#include "core/NimLog.h"

const WSTableData::TableRow* NimGrid::Current() const
{
    return selected >= 0 && selected < int(table.rows.size()) ? &table.rows[selected] : nullptr;
}

void NimGrid::Present(WSTableData::Table data, const WSTableData::ViewFilter& state, bool reset)
{
    const auto id = Current() ? Current()->identity : L"";
    if (table.columns.size() != data.columns.size() ||
        !std::equal(data.columns.begin(), data.columns.end(), table.columns.begin(),
                    [](const auto& a, const auto& b)
                    {
                        return a.title == b.title;
                    }))
    {
        columnWidths_.clear();
    }
    if (!WSTableData::CompleteRows(data))
    {
        NimLog::Warn("ui.grid.incomplete_rows");
    }
    table = std::move(data);
    filter = state;
    selected = hover = resize = -1;
    drag = 0;
    if (reset)
    {
        x_ = y_ = 0;
    }
    else if (!id.empty())
    {
        for (int i = 0; i < int(table.rows.size()); ++i)
        {
            if (table.rows[i].identity == id)
            {
                selected = i;
                break;
            }
        }
    }
}

int NimGrid::Column(int x) const
{
    int i = int(std::upper_bound(edges_.begin(), edges_.end(), x + x_) - edges_.begin()) - 1;
    return i >= 0 && i < int(table.columns.size()) && x < width_ ? i : -1;
}

int NimGrid::Row(int y) const
{
    if (y < head_)
    {
        return -1;
    }
    const int row = (y - head_ + y_) / line_;
    if (row >= static_cast<int>(table.rows.size()) || (row + 1) * line_ - y_ > height_)
    {
        return -1;
    }
    return row;
}

int NimGrid::Border(int x) const
{
    for (int i = 1; i < int(edges_.size()); ++i)
    {
        if (std::abs(edges_[i] - x_ - x) <= 4)
        {
            return i - 1;
        }
    }
    return -1;
}

void NimGrid::Resize(int index, int width)
{
    if (index < 0 || index >= int(table.columns.size()))
    {
        return;
    }
    if (columnWidths_.empty())
    {
        for (size_t i = 1; i < edges_.size(); ++i)
        {
            columnWidths_.push_back(edges_[i] - edges_[i - 1]);
        }
    }
    columnWidths_[index] = std::clamp(width, 52, 680);
}

void NimGrid::Fit(NimCanvas& canvas, int i)
{
    int w = canvas.Width(table.columns[i].title) + 16;
    for (auto& r : table.rows)
    {
        w = std::max(w, canvas.Width(r.cells[i].text));
    }
    Resize(i, w + 18);
}

void NimGrid::Scroll(int delta, bool horizontal)
{
    if (horizontal || !maxY_)
    {
        x_ = std::clamp(x_ + delta * 40, 0, maxX_);
    }
    else
    {
        y_ = std::clamp(y_ + delta * line_, 0, maxY_);
    }
}

NimRect NimGrid::Thumb(bool horizontal) const
{
    int span = horizontal ? width_ : height_, limit = horizontal ? maxX_ : maxY_;
    if (!limit || !span)
    {
        return {};
    }
    int length = std::min(span, std::max(bar_ * 2, Ratio(span, span, span + limit)));
    int pos = Ratio(span - length, horizontal ? x_ : y_, limit);
    return horizontal ? NimRect{pos, head_ + height_, length, bar_}
                      : NimRect{width_, head_ + pos, bar_, length};
}

std::wstring NimGrid::Copy() const
{
    std::wstring text;
    if (auto* row = Current())
    {
        for (size_t i = 0; i < row->cells.size(); ++i)
        {
            if (i)
            {
                text += L'\t';
            }
            text += row->cells[i].text;
        }
    }
    return text;
}

// 只绘制视口内的整行。行高、滚动位置和列边界沿用 Windows 版几何模型。
void NimGrid::Paint(NimCanvas& painter, NimRect r)
{
    constexpr uint32_t tones[] = {0xffdce8f6, 0xff9cb4cc, 0xff8bc9ff, 0xffff848a,
                                  0xff4dd8a7, 0xffffc36e, 0xffff727c, 0xff6ae6d0};
    painter.Fill(r, 0xff101d2d);
    painter.Save({r.x, r.y, width_, head_ + height_});
    auto row = [&](int i, int y)
    {
        const bool header = i < 0;
        int h = header ? head_ : line_;
        uint32_t bg = i % 2 ? 0xff152436 : 0xff122031;
        if (header)
        {
            bg = 0xff1d3146;
        }
        else if (i == selected)
        {
            bg = 0xff1d4c54;
        }
        else if (i == hover)
        {
            bg = 0xff1f384d;
        }
        painter.Fill({r.x, y, width_, h - 1}, bg);
        painter.Fill({r.x, y + h - 1, width_, 1}, 0xff263a4e);
        if (!header && selected == i)
        {
            painter.Fill({r.x, y, 3, h - 1}, 0xff5ad8c7);
        }
        for (int j = 0; j < int(table.columns.size()); ++j)
        {
            int x = r.x + edges_[j] - x_, w = edges_[j + 1] - edges_[j];
            if (x >= r.x + width_)
            {
                break;
            }
            if (x + w <= r.x)
            {
                continue;
            }
            const auto& col = table.columns[j];
            const bool sorted = header && j == filter.sortColumn;
            auto label = header ? col.title : table.rows[i].cells[j].text;
            if (sorted)
            {
                label += filter.descending ? L" ↓" : L" ↑";
            }
            const uint32_t ink =
                header ? (sorted ? 0xff62e9d5 : 0xffbbd2e8) : tones[int(table.rows[i].cells[j].tone)];
            painter.Text({x + 7, y + 1, w - 14, h - 3}, label, ink, header ? 13 : 14,
                         !header && col.right ? 2 : 0);
            if (header)
            {
                painter.Fill({x + w - 1, y + 7, 1, h - 14}, 0xff354c62);
            }
        }
    };
    row(-1, r.y);
    const int top = y_ / line_;
    for (int i = top; i < int(table.rows.size()) && (i - top + 1) * line_ <= height_; ++i)
    {
        row(i, r.y + head_ + (i - top) * line_);
    }
    if (table.rows.empty())
    {
        painter.Text({r.x, r.y + head_, width_, height_}, L"暂无数据", tones[1], 14, 1);
    }
    painter.Restore();
    for (bool horizontal : {false, true})
    {
        auto thumb = Thumb(horizontal);
        thumb.x += r.x;
        thumb.y += r.y;
        painter.Fill(thumb.Inset(1, 1), 0xff43647d);
    }
}
