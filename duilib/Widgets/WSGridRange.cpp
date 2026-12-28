#include "WSTable.h"
#include <limits>

void WSTable::FreezeRows(int rows)
{
    frozenRows_ = std::max(0, rows);
    Move(0);
    InvalidatePaint(bounds_);
}

int WSTable::Pinned() const
{
    return std::min({frozenRows_, Count(), Page() - 1});
}

int WSTable::VisualRow(int dataRow) const
{
    if (dataRow < 0 || dataRow >= count_)
    {
        return -1;
    }
    if (reader_)
    {
        return dataRow;
    }
    const auto it = std::find(order_.begin(), order_.end(), dataRow);
    return it == order_.end() ? -1 : int(it - order_.begin());
}

// 冻结区始终从第零行计数，滚动偏移量只对应下方的普通行。
int WSTable::RowAt(int y) const
{
    int top = bounds_.y + Header();
    if (y < top || y >= bounds_.Bottom())
    {
        return -1;
    }
    int row = (y - top) / theme.row;
    if (row >= Pinned())
    {
        row += first_;
    }
    return row < Count() ? row : -1;
}

int WSTable::Span(int row, int column) const
{
    auto found = merges_.find({row, column});
    if (found == merges_.end() || found->second > int(cells_.size()) - column)
    {
        return 1;
    }
    for (int i = column; i < column + found->second; ++i)
    {
        if (cells_[i].w <= 0)
        {
            return 1;
        }
    }
    return found->second;
}

int WSTable::ColumnAt(int row, int x) const
{
    for (int j = 0; j < int(cells_.size());)
    {
        int span = Span(row, j);
        if (cells_[j].w > 0 && x >= cells_[j].x && x < cells_[j + span - 1].Right())
        {
            return j;
        }
        j += span;
    }
    return -1;
}

bool WSTable::MergeCells(int row, int column, int columns)
{
    if (row < 0 || row >= count_ || column < 0 || columns < 2 || columns > int(items.size()) - column ||
        (column < frozen_ && column + columns > frozen_))
    {
        return false;
    }
    for (const auto& entry : merges_)
    {
        auto start = entry.first.second;
        if (entry.first.first == row && start < column + columns && column < start + entry.second)
        {
            return false;
        }
    }
    merges_[{row, column}] = columns;
    InvalidatePaint(bounds_);
    return true;
}

void WSTable::ClearMerges()
{
    merges_.clear();
    InvalidatePaint(bounds_);
}

void WSTable::GroupHeaders(NimCanvas& p)
{
    const auto n = std::min(headers_.size(), cells_.size());
    for (size_t i = 0; i < n;)
    {
        size_t end = i + 1;
        while (end < n && headers_[end] == headers_[i])
        {
            ++end;
        }
        size_t first = i;
        while (first < end && cells_[first].w <= 0)
        {
            ++first;
        }
        size_t last = end;
        while (last > first && cells_[last - 1].w <= 0)
        {
            --last;
        }
        if (first < last)
        {
            const auto x = cells_[first].x;
            NimRect group{x, bounds_.y, cells_[last - 1].Right() - x, theme.row};
            p.Stroke(group, theme.line);
            Label(p, group.Inset(4, 1), headers_[i], theme.ink, 1, true);
        }
        i = end;
    }
}

void WSTable::SelectRange(int firstRow, int firstColumn, int lastRow, int lastColumn)
{
    if (std::min(firstRow, lastRow) < 0 || std::max(firstRow, lastRow) >= Count() ||
        std::min(firstColumn, lastColumn) < 0 || std::max(firstColumn, lastColumn) >= int(items.size()))
    {
        return;
    }
    anchorRow_ = firstRow;
    anchorColumn_ = firstColumn;
    selected = Id(lastRow);
    column_ = lastColumn;
    rangeActive_ = true;
    InvalidatePaint(bounds_);
}

std::wstring WSTable::CopyRange() const
{
    const int current = VisualRow(selected);
    if (current < 0)
    {
        return {};
    }
    int start = current, end = current;
    int left = Flag(L"cellselection") ? column_ : 0;
    int right = Flag(L"cellselection") ? column_ : int(items.size()) - 1;
    if (rangeActive_)
    {
        start = std::min(anchorRow_, current);
        end = std::max(anchorRow_, current);
        left = std::min(anchorColumn_, column_);
        right = std::max(anchorColumn_, column_);
    }
    std::wstring data;
    for (int i = start; i <= end; ++i)
    {
        if (i > start)
        {
            data += L"\r\n";
        }
        auto cells = Row(Id(i));
        for (int j = left; j <= right; ++j)
        {
            if (j > left)
            {
                data += L'\t';
            }
            if (j < int(cells.size()))
            {
                data += cells[j];
            }
        }
    }
    return data;
}

// 一次性保存原始行号，再校验每格，避免按排序列粘贴时把后续值写到其他行。
bool WSTable::PasteRange(const std::wstring& data)
{
    if (!Flag(L"editable", tag == L"WSPropertyGrid") || (reader_ && !model_) || data.empty())
    {
        return false;
    }
    int row = VisualRow(selected);
    if (row < 0)
    {
        return false;
    }
    const int left = rangeActive_ ? std::min(anchorColumn_, column_) : column_;
    if (rangeActive_)
    {
        row = std::min(anchorRow_, row);
    }
    if (left == 0 && (IsTree() || tag == L"WSPropertyGrid"))
    {
        return false;
    }
    std::vector<WSCellEdit> edits;
    for (auto line : Split(data, L'\n'))
    {
        if (!line.empty() && line.back() == L'\r')
        {
            line.pop_back();
        }
        int id = Id(row++);
        int column = left;
        auto cells = Split(line, L'\t');
        if (line.empty() || line.back() == L'\t')
        {
            cells.emplace_back();
        }
        for (const auto& value : cells)
        {
            if (!ValidateCell(id, column, value))
            {
                return false;
            }
            edits.push_back({size_t(id), size_t(column), value});
            ++column;
        }
    }
    if (model_)
    {
        return model_->EditBatch(edits);
    }
    for (auto& edit : edits)
    {
        auto& cells = rows_[edit.row];
        if (edit.column >= cells.size())
        {
            cells.resize(edit.column + 1);
        }
        cells[edit.column] = std::move(edit.value);
    }
    Rebuild();
    InvalidatePaint(bounds_);
    return true;
}

std::map<std::wstring, double> WSTable::GroupTotals(int groupColumn, int valueColumn) const
{
    std::map<std::wstring, double> totals;
    if (groupColumn < 0 || valueColumn < 0)
    {
        return totals;
    }
    for (int i = 0; i < Count(); ++i)
    {
        auto row = Row(Id(i));
        if (std::max(groupColumn, valueColumn) < int(row.size()))
        {
            double value = Parse(row[valueColumn], std::numeric_limits<double>::quiet_NaN());
            if (std::isfinite(value))
            {
                totals[row[groupColumn]] += value;
            }
        }
    }
    return totals;
}
