#include "WSTableData.h"
#include <algorithm>
#include <cstdint>

bool WSTableData::CompleteRows(Table& table)
{
    bool complete = true;
    for (auto& row : table.rows)
    {
        if (row.cells.size() < table.columns.size())
        {
            row.cells.resize(table.columns.size());
            complete = false;
        }
    }
    return complete;
}

// 用 64 位中间值保留高 DPI 下的像素精度，正负拖动都按最近整数取整。
int WSTableData::Geometry::Ratio(int value, int numerator, int denominator)
{
    if (denominator <= 0)
    {
        return 0;
    }
    const auto product = static_cast<std::int64_t>(value) * numerator;
    return static_cast<int>((product + (product < 0 ? -1 : 1) * (denominator / 2)) / denominator);
}

// 先给滚动条留出位置，再计算可见行和每列的边界。
void WSTableData::Geometry::Reflow(const Table& table, int width, int height, int scale)
{
    const auto pixels = [scale](int size)
    {
        return (std::max)(1, Ratio(size, scale, 100));
    };
    const int topRow = y_ / line_;
    line_ = pixels(36);
    head_ = pixels(38);
    bar_ = pixels(12);
    if (columnWidths_.size() != table.columns.size())
    {
        columnWidths_.clear();
    }
    int needed = 0;
    edges_ = {0};
    for (size_t i = 0; i < table.columns.size(); ++i)
    {
        needed += columnWidths_.empty() ? pixels(table.columns[i].width) : columnWidths_[i];
        edges_.push_back(needed);
    }
    const int rowsHeight = int(table.rows.size()) * line_;
    height_ = (std::max)(0, height - head_ - (needed > width ? bar_ : 0));
    width_ = (std::max)(0, width - (rowsHeight > height_ ? bar_ : 0));
    height_ = (std::max)(0, height - head_ - (needed > width_ ? bar_ : 0));
    if (needed && width_ > needed && columnWidths_.empty())
    {
        for (auto& edge : edges_)
        {
            edge = Ratio(edge, width_, needed);
        }
    }
    maxX_ = (std::max)(0, needed - width_);
    // 可滚动时把零头均摊到每行，底部不露出半截汉字。
    if (height_ >= line_ && rowsHeight > height_)
    {
        const int slots = height_ / line_;
        line_ = (std::min)(height_ / slots, pixels(44));
    }
    const int visible = (std::max)(1, height_ / line_);
    maxY_ = (std::max)(0, int(table.rows.size()) - visible) * line_;
    y_ = topRow * line_;
    x_ = std::clamp(x_, 0, maxX_);
    y_ = std::clamp(y_, 0, maxY_);
}
