#include "duilib/UIlib.h"
#include "core/NimLog.h"
#include <algorithm>

const WSGrid::TableRow* WSGrid::Current() const
{
    return current_ >= 0 && current_ < int(table_.rows.size()) ? &table_.rows[current_] : nullptr;
}

// 表格刷新后按记录标识找回选中行，筛选或翻页时重置视图。
void WSGrid::Present(Table data, const ViewFilter& view, bool reset)
{
    auto* record = Current();
    const auto id = record ? record->identity : L"";
    if (data.columns.size() != table_.columns.size() ||
        !std::equal(data.columns.begin(), data.columns.end(), table_.columns.begin(),
                    [](const auto& a, const auto& b)
                    {
                        return a.title == b.title;
                    }))
    {
        columnWidths_.clear();
        resizing_ = -1;
    }
    if (!WSTableData::CompleteRows(data))
    {
        NimLog::Warn("ui.grid.incomplete_rows");
    }
    table_ = std::move(data);
    state_ = view;
    current_ = hover_ = -1;
    if (reset)
    {
        x_ = y_ = 0;
        drag_ = 0;
    }
    else if (!id.empty())
    {
        for (int i = 0; i < int(table_.rows.size()); ++i)
        {
            if (table_.rows[i].identity == id)
            {
                current_ = i;
                break;
            }
        }
    }
    Layout();
    Invalidate();
}

void WSGrid::SetPos(ui::UiRect rect)
{
    ui::Control::SetPos(rect);
    Layout();
}

void WSGrid::Layout()
{
    Reflow(table_, GetWidth(), GetHeight(), ui::DpiManager::GetInstance()->GetScale());
}

void WSGrid::Move(int x, int y)
{
    x_ = std::clamp(x, 0, maxX_);
    y_ = (std::clamp(y, 0, maxY_) + line_ / 2) / line_ * line_;
    Invalidate();
}

ui::UiRect WSGrid::Thumb(bool horizontal) const
{
    int span = horizontal ? width_ : height_;
    int limit = horizontal ? maxX_ : maxY_;
    if (!limit || !span)
    {
        return {};
    }
    int length = (std::min)(span, (std::max)(bar_ * 2, Ratio(span, span, span + limit)));
    int pos = Ratio(span - length, horizontal ? x_ : y_, limit);
    return horizontal ? ui::UiRect(pos, height_ + head_, pos + length, height_ + head_ + bar_)
                      : ui::UiRect(width_, pos + head_, width_ + bar_, pos + head_ + length);
}

int WSGrid::BorderAt(int x) const
{
    for (int i = 1; i < int(edges_.size()); ++i)
    {
        if (std::abs(edges_[i] - x_ - x) <= NimUi::Scale(4))
        {
            return i - 1;
        }
    }
    return -1;
}

// 保留调整后的像素宽度，刷新数据和重新排序都不重置列宽。
void WSGrid::ResizeColumn(int index, int width)
{
    if (columnWidths_.empty())
    {
        for (size_t i = 1; i < edges_.size(); ++i)
        {
            columnWidths_.push_back(edges_[i] - edges_[i - 1]);
        }
    }
    columnWidths_[index] = std::clamp(width, NimUi::Scale(56), NimUi::Scale(640));
    Layout();
    Invalidate();
}

void WSGrid::Copy()
{
    const auto* row = Current();
    if (!row || !GetWindow())
    {
        return;
    }
    std::wstring value;
    // 保留首列空单元格，粘贴到表格时后续列不会左移。
    for (size_t i = 0; i < row->cells.size(); ++i)
    {
        if (i)
        {
            value += L"\t";
        }
        value += row->cells[i].text;
    }
    NimUi::Copy(GetWindow()->GetHWND(), value);
}
