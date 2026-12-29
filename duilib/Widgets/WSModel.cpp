#include "WSModel.h"
#include <numeric>
#include <limits>
#include <sstream>
#include <cwctype>

WSConnection WSAbstractItemModel::Observe(std::function<void()> handler)
{
    if (!handler)
    {
        return {};
    }
    return ObserveChanges(
        [handler = std::move(handler)](const WSModelChange&)
        {
            handler();
        });
}

WSConnection WSAbstractItemModel::ObserveChanges(std::function<void(const WSModelChange&)> handler)
{
    auto weak = weak_from_this();
    if (weak.expired() || !handler)
    {
        return {};
    }
    auto id = ++serial_;
    listeners_[id] = std::move(handler);
    return WSConnection(
        [weak, id]
        {
            if (auto model = weak.lock())
            {
                model->listeners_.erase(id);
            }
        });
}

void WSAbstractItemModel::Changed(const WSModelChange& change)
{
    auto listeners = listeners_;
    for (auto& pair : listeners)
    {
        if (listeners_.count(pair.first))
        {
            pair.second(change);
        }
    }
}

int WSAbstractItemModel::Locate(const std::wstring& id) const
{
    for (size_t i = 0; !id.empty() && i < Size(); ++i)
    {
        if (At(i).id == id)
        {
            return int(i);
        }
    }
    return -1;
}

size_t WSTableModel::Size() const
{
    return rows_.size();
}

WSRecord WSTableModel::At(size_t index) const
{
    return rows_.at(index);
}

int WSTableModel::Locate(const std::wstring& id) const
{
    auto it = lookup_.find(id);
    return it == lookup_.end() ? -1 : int(it->second);
}

bool WSTableModel::Edit(size_t index, size_t column, const std::wstring& value)
{
    if (index >= rows_.size() || column >= rows_[index].cells.size())
    {
        return false;
    }
    if (rows_[index].cells[column] != value)
    {
        rows_[index].cells[column] = value;
        Changed({WSModelChange::Kind::Cells, index, index, column, column});
    }
    return true;
}

// 完整校验标识和层级后才替换旧数据，重复标识不会破坏已显示的选择。
bool WSTableModel::Reset(std::vector<WSRecord> rows)
{
    std::map<std::wstring, size_t> next;
    int maxDepth = 0;
    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto& row = rows[i];
        if (row.id.empty() || row.depth < 0 || row.depth > maxDepth || !next.emplace(row.id, i).second)
        {
            return false;
        }
        maxDepth = row.depth + 1;
    }
    rows_.swap(rows);
    lookup_.swap(next);
    Changed();
    return true;
}

bool WSTableModel::Append(WSRecord row)
{
    if (row.id.empty() || row.depth < 0 || row.depth > (rows_.empty() ? 0 : rows_.back().depth + 1) ||
        lookup_.count(row.id))
    {
        return false;
    }
    lookup_[row.id] = rows_.size();
    rows_.push_back(std::move(row));
    Changed({WSModelChange::Kind::Insert, rows_.size() - 1, rows_.size() - 1});
    return true;
}

bool WSTableModel::Remove(const std::wstring& id)
{
    const int n = Locate(id);
    if (n < 0)
    {
        return false;
    }
    if (n + 1 < int(rows_.size()) && rows_[n + 1].depth > (n == 0 ? 0 : rows_[n - 1].depth + 1))
    {
        return false;
    }
    lookup_.erase(id);
    rows_.erase(rows_.begin() + n);
    for (size_t i = size_t(n); i < rows_.size(); ++i)
    {
        lookup_[rows_[i].id] = i;
    }
    Changed({WSModelChange::Kind::Remove, size_t(n), size_t(n)});
    return true;
}

bool WSTreeModel::AddChild(const std::wstring& parent, WSRecord row)
{
    int n = Locate(parent);
    if (n < 0)
    {
        return false;
    }
    row.depth = At(n).depth + 1;
    std::vector<WSRecord> next;
    size_t i = 0;
    while (i < Size() && (i <= size_t(n) || At(i).depth >= row.depth))
    {
        next.push_back(At(i++));
    }
    next.push_back(std::move(row));
    while (i < Size())
    {
        next.push_back(At(i++));
    }
    return Reset(std::move(next));
}

bool WSTreeModel::RemoveBranch(const std::wstring& id)
{
    const int n = Locate(id);
    if (n < 0)
    {
        return false;
    }
    int depth = At(n).depth;
    std::vector<WSRecord> next;
    size_t i = 0;
    for (; i < size_t(n); ++i)
    {
        next.push_back(At(i));
    }
    for (++i; i < Size() && At(i).depth > depth; ++i)
    {
    }
    for (; i < Size(); ++i)
    {
        next.push_back(At(i));
    }
    return Reset(std::move(next));
}

void WSSortFilterModel::Source(const std::shared_ptr<WSAbstractItemModel>& source)
{
    for (auto next = source; next;)
    {
        if (next.get() == this)
        {
            return;
        }
        auto proxy = std::dynamic_pointer_cast<WSSortFilterModel>(next);
        next = proxy ? proxy->source_ : nullptr;
    }
    observer_.Disconnect();
    source_ = source;
    if (source_)
    {
        observer_ = source_->ObserveChanges(
            [this](const WSModelChange& change)
            {
                // 未触及排序、筛选列时只转换行号，不重新扫描和排序数据源。
                auto touches = [&](int column)
                {
                    return column >= 0 && size_t(column) >= change.firstColumn &&
                           size_t(column) <= change.lastColumn;
                };
                if (change.kind != WSModelChange::Kind::Cells || touches(sort_) ||
                    (!query_.empty() && (filter_ < 0 || touches(filter_))) || change.lastRow >= source_->Size())
                {
                    Rebuild();
                    return;
                }
                if (sort_ < 0 && query_.empty())
                {
                    Changed(change);
                    return;
                }
                auto region = change;
                region.firstRow = index_.size();
                region.lastRow = 0;
                for (size_t i = change.firstRow; i <= change.lastRow; ++i)
                {
                    auto it = lookup_.find(source_->At(i).id);
                    if (it != lookup_.end())
                    {
                        region.firstRow = std::min(region.firstRow, it->second);
                        region.lastRow = std::max(region.lastRow, it->second);
                    }
                }
                if (region.firstRow < index_.size())
                {
                    Changed(region);
                }
            });
    }
    Rebuild();
}

void WSSortFilterModel::Filter(const std::wstring& text, int column)
{
    query_ = text;
    filter_ = column;
    Rebuild();
}

void WSSortFilterModel::Sort(int column, bool descending)
{
    sort_ = column;
    desc_ = descending;
    Rebuild();
}

void WSSortFilterModel::Rebuild()
{
    index_.clear();
    lookup_.clear();
    if (!source_)
    {
        Changed();
        return;
    }
    std::vector<double> numbers;
    std::vector<std::wstring> keys;
    if (sort_ >= 0)
    {
        keys.resize(source_->Size());
        numbers.resize(source_->Size(), std::numeric_limits<double>::infinity());
    }
    for (size_t i = 0; i < source_->Size(); ++i)
    {
        auto record = source_->At(i);
        bool match = query_.empty();
        for (size_t c = 0; c < record.cells.size() && !match; ++c)
        {
            match = (filter_ < 0 || int(c) == filter_) && record.cells[c].find(query_) != std::wstring::npos;
        }
        if (match)
        {
            index_.push_back(i);
            if (sort_ >= 0 && sort_ < int(record.cells.size()))
            {
                keys[i] = record.cells[sort_];
                std::wistringstream in(keys[i]);
                in.imbue(std::locale::classic());
                double number;
                if (in >> number && std::isfinite(number))
                {
                    in >> std::ws;
                    if (in.eof())
                    {
                        numbers[i] = number;
                    }
                }
            }
        }
    }
    if (sort_ >= 0)
    {
        std::stable_sort(index_.begin(), index_.end(),
                         [&](size_t a, size_t b)
                         {
                             if (numbers[a] != numbers[b])
                             {
                                 return desc_ ? numbers[a] > numbers[b] : numbers[a] < numbers[b];
                             }
                             return desc_ ? keys[a] > keys[b] : keys[a] < keys[b];
                         });
    }
    for (size_t i = 0; i < index_.size(); ++i)
    {
        lookup_[source_->At(index_[i]).id] = i;
    }
    Changed();
}

int WSSortFilterModel::Locate(const std::wstring& id) const
{
    auto it = lookup_.find(id);
    return it == lookup_.end() ? -1 : int(it->second);
}

size_t WSSortFilterModel::Size() const
{
    return index_.size();
}

WSRecord WSSortFilterModel::At(size_t index) const
{
    return source_->At(index_.at(index));
}

bool WSSortFilterModel::Edit(size_t index, size_t column, const std::wstring& value)
{
    return index < index_.size() && source_->Edit(index_[index], column, value);
}

void WSSelectionModel::Select(const std::wstring& id, bool extend)
{
    if (!extend)
    {
        selection_.clear();
    }
    if (!id.empty() && (!extend || !selection_.erase(id)))
    {
        selection_.insert(id);
    }
    current_ = selection_.count(id) ? id : selection_.empty() ? L"" : *selection_.begin();
    auto handlers = callbacks_;
    for (const auto& pair : handlers)
    {
        if (callbacks_.count(pair.first))
        {
            pair.second();
        }
    }
}

bool WSSelectionModel::Contains(const std::wstring& id) const
{
    return selection_.count(id) != 0;
}

const std::wstring& WSSelectionModel::Current() const
{
    return current_;
}

WSConnection WSSelectionModel::Observe(std::function<void()> handler)
{
    auto weak = weak_from_this();
    if (weak.expired() || !handler)
    {
        return {};
    }
    auto n = ++next_;
    callbacks_[n] = std::move(handler);
    return WSConnection(
        [weak, n]
        {
            if (auto model = weak.lock())
            {
                model->callbacks_.erase(n);
            }
        });
}

// 自定义数据源默认只接受一次修改。多格写入需要数据源明确支持整批提交。
bool WSAbstractItemModel::EditBatch(const std::vector<WSCellEdit>& edits)
{
    return edits.size() == 1 && Edit(edits[0].row, edits[0].column, edits[0].value);
}

bool WSTableModel::EditBatch(const std::vector<WSCellEdit>& edits)
{
    for (const auto& change : edits)
    {
        if (change.row >= rows_.size() || change.column >= rows_[change.row].cells.size())
        {
            return false;
        }
    }
    WSModelChange region;
    for (const auto& change : edits)
    {
        auto& cell = rows_[change.row].cells[change.column];
        if (cell == change.value)
        {
            continue;
        }
        cell = change.value;
        if (region.kind == WSModelChange::Kind::Reset)
        {
            region = {WSModelChange::Kind::Cells, change.row, change.row, change.column, change.column};
        }
        else
        {
            region.firstRow = std::min(region.firstRow, change.row);
            region.lastRow = std::max(region.lastRow, change.row);
            region.firstColumn = std::min(region.firstColumn, change.column);
            region.lastColumn = std::max(region.lastColumn, change.column);
        }
    }
    if (region.kind == WSModelChange::Kind::Cells)
    {
        Changed(region);
    }
    return true;
}

bool WSSortFilterModel::EditBatch(const std::vector<WSCellEdit>& edits)
{
    auto changes = edits;
    for (auto& change : changes)
    {
        if (change.row >= index_.size())
        {
            return false;
        }
        change.row = index_[change.row];
    }
    return source_ && source_->EditBatch(changes);
}
