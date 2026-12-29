#include "WSTable.h"
#include "WSSpinArrows.h"
#include "WSColor.h"
#include <iomanip>
#include "WSOverlay.h"
#include "core/NimDateTime.h"
#include <limits>
#include <sstream>

void WSTable::SetModel(const std::shared_ptr<WSAbstractItemModel>& model,
                       const std::shared_ptr<WSSelectionModel>& selection)
{
    modelChange_.Disconnect();
    selectionChange_.Disconnect();
    model_ = model;
    selection_ = selection ? selection : std::make_shared<WSSelectionModel>();
    reader_ = {};
    rows_.clear();
    treeIds_.clear();
    anchorRow_ = anchorColumn_ = -1;
    rangeActive_ = selecting_ = false;
    merges_.clear();
    checked_.clear();
    folded_.clear();
    locked_.clear();
    if (model_)
    {
        modelChange_ = model_->ObserveChanges(
            [this](const WSModelChange& change)
            {
                ApplyModelChange(change);
            });
    }
    selectionChange_ = selection_->Observe(
        [this]
        {
            SyncSelection();
        });
    SyncModel();
}

// 单元格内容变化时保留编辑、选区与合并状态。结构和筛选规则变化再走完整同步。
void WSTable::ApplyModelChange(const WSModelChange& change)
{
    if (!model_ || change.kind != WSModelChange::Kind::Cells || model_->Size() != size_t(count_) ||
        change.firstRow > change.lastRow || change.lastRow >= size_t(count_) || sort_ >= 0 || !filter_.empty())
    {
        SyncModel();
        return;
    }
    if (IsTree())
    {
        for (auto i = change.firstRow; i <= change.lastRow; ++i)
        {
            auto record = model_->At(i);
            if (record.id != treeIds_[i] || record.depth != Depth(int(i)))
            {
                SyncModel();
                return;
            }
            if (record.cells.empty())
            {
                record.cells.emplace_back();
            }
            record.cells[0].insert(0, record.depth, L'>');
            rows_[i] = std::move(record.cells);
        }
    }
    const auto pinned = Pinned();
    int first = -1, last = -1;
    for (int pos = 0; pos <= Page(); ++pos)
    {
        auto index = Id(pos < pinned ? pos : first_ + pos);
        if (index >= 0 && size_t(index) >= change.firstRow && size_t(index) <= change.lastRow)
        {
            if (first < 0)
            {
                first = pos;
            }
            last = pos;
        }
    }
    if (first >= 0)
    {
        int top = bounds_.y + Header() + first * theme.row;
        int height = std::min(bounds_.Bottom() - top, (last - first + 1) * theme.row);
        if (height > 0)
        {
            InvalidatePaint({bounds_.x, top, bounds_.w, height});
        }
    }
}

// 表格只按需读取可见行，树表要先解析层级和折叠关系。
void WSTable::SyncModel()
{
    editing_ = false;
    rangeActive_ = selecting_ = false;
    anchorRow_ = -1;
    merges_.clear();
    count_ = model_ ? int(std::min<size_t>(model_->Size(), 100000000)) : 0;
    if (IsTree())
    {
        // 重排、插入或删除后按原记录标识恢复树的状态，不能沿用旧行号。
        const auto remap = [this](std::set<int>& states)
        {
            std::set<int> next;
            for (int row : states)
            {
                if (model_ && row >= 0 && row < int(treeIds_.size()))
                {
                    int index = model_->Locate(treeIds_[row]);
                    if (index >= 0 && index < count_)
                    {
                        next.insert(index);
                    }
                }
            }
            states.swap(next);
        };
        remap(checked_);
        remap(folded_);
        remap(locked_);
        treeIds_.clear();
        rows_.clear();
        for (int i = 0; i < count_; ++i)
        {
            auto record = model_->At(i);
            treeIds_.push_back(record.id);
            if (record.cells.empty())
            {
                record.cells.emplace_back();
            }
            record.cells[0].insert(0, std::clamp(record.depth, 0, 128), L'>');
            rows_.push_back(std::move(record.cells));
        }
    }
    else if (model_)
    {
        reader_ = [source = model_](size_t index)
        {
            return source->At(index).cells;
        };
    }
    Rebuild();
    Move(0);
    SyncSelection();
}

void WSTable::SyncSelection()
{
    selected = model_ && selection_ ? model_->Locate(selection_->Current()) : -1;
    InvalidatePaint(bounds_);
}

void WSTable::SelectRecord(bool extend)
{
    if (model_ && selection_ && selected >= 0 && selected < count_)
    {
        selection_->Select(model_->At(selected).id, extend);
    }
}

void WSTable::SetColumnDelegate(int column, WSItemDelegate delegate)
{
    columns_[column] = std::move(delegate);
    Refresh();
}

void WSTable::SetRowDelegate(int row, WSItemDelegate delegate)
{
    editors_[row] = std::move(delegate);
    Refresh();
}

WSItemDelegate WSTable::Delegate(int row, int column) const
{
    auto it = editors_.find(row);
    if (it != editors_.end() && column == 1)
    {
        return it->second;
    }
    auto col = columns_.find(column);
    return col == columns_.end() ? WSItemDelegate{} : col->second;
}

bool WSTable::ValidateCell(int row, int column, const std::wstring& value) const
{
    using Kind = WSItemDelegate::Kind;
    if (row < 0 || row >= count_ || column < 0 || column >= int(items.size()))
    {
        return false;
    }
    auto editor = Delegate(row, column);
    if (value.empty() && Flag(L"allowempty") && editor.type != Kind::ReadOnly)
    {
        return true;
    }
    if (editor.type == Kind::ReadOnly || (editor.valid && !editor.valid(value)))
    {
        return false;
    }
    if (editor.type == Kind::Number)
    {
        auto number = Parse(value, std::numeric_limits<double>::quiet_NaN());
        if (!std::isfinite(number) || number < editor.minimum || number > editor.maximum ||
            (editor.integral && std::floor(number) != number))
        {
            return false;
        }
    }
    if (editor.type == Kind::Date && !NimDateTime::Parse(value))
    {
        return false;
    }
    if (editor.type == Kind::Color || editor.type == Kind::ColorList)
    {
        if (!WSColor::Valid(value, editor.type == Kind::ColorList))
        {
            return false;
        }
    }
    if (editor.type == Kind::Choice &&
        std::find(editor.choices.begin(), editor.choices.end(), value) == editor.choices.end())
    {
        return false;
    }
    if (editor.type == Kind::Check && value != L"1" && value != L"0" && value != L"true" && value != L"false")
    {
        return false;
    }
    if (editor.type == Kind::Progress)
    {
        const auto percent = Parse(value, -1);
        if (percent < 0 || percent > 100)
        {
            return false;
        }
    }
    return true;
}

bool WSTable::UpdateCell(int row, int column, const std::wstring& value)
{
    if (!ValidateCell(row, column, value))
    {
        return false;
    }
    if (model_)
    {
        return model_->Edit(row, column, value);
    }
    if (!reader_)
    {
        auto& cells = rows_[row];
        if (column >= int(cells.size()))
        {
            cells.resize(column + 1);
        }
        auto depth = column == 0 && IsTree() ? Depth(row) : 0;
        cells[column] = std::wstring(depth, L'>') + value;
        if (sort_ >= 0 || !filter_.empty() || IsTree())
        {
            Rebuild();
        }
    }
    InvalidatePaint(bounds_);
    return true;
}

bool WSTable::DrawDelegate(NimCanvas& p, NimRect cell, int row, int column, const std::wstring& label)
{
    if (columns_.empty() && editors_.empty())
    {
        return false;
    }
    using Kind = WSItemDelegate::Kind;
    auto editor = Delegate(row, column);
    switch (editor.type)
    {
    case Kind::Check:
        CheckBox(p, {cell.x + 3, cell.y, 24, cell.h}, label == L"true" || label == L"1",
                 cell.Has(mouseX_, mouseY_));
        return true;
    case Kind::Choice:
    {
        auto it = std::find(editor.choices.begin(), editor.choices.end(), label);
        const auto index = size_t(it - editor.choices.begin());
        const auto& display = it != editor.choices.end() && index < editor.choiceLabels.size()
                                  ? editor.choiceLabels[index]
                                  : label;
        WSPainter::Icon(p, {cell.Right() - 20, cell.y + cell.h / 2 - 8, 16, 16}, L"chevron-down", theme.muted);
        Label(p, {cell.x + 5, cell.y, cell.w - 28, cell.h}, display);
        return true;
    }
    case Kind::Progress:
        Rule(p, {cell.x + 6, cell.y + cell.h / 2 - 2, cell.w - 56, 5}, Parse(label, 0) * .01, theme.accent);
        Label(p, {cell.Right() - 48, cell.y, 43, cell.h}, label + L"%", theme.ink, 2);
        return true;
    case Kind::Number:
        if (editor.step > 0 && Flag(L"editable", tag == L"WSPropertyGrid"))
        {
            PaintArrows(p, cell, editor, label);
            auto field = cell.Inset(6, 0);
            field.w -= WSSpinArrows::Width(cell);
            Label(p, field, label);
            return true;
        }
        return false;
    case Kind::Color:
    case Kind::ColorList:
    {
        auto colors = Split(label);
        const int count = std::clamp(int(colors.size()), 1, 3);
        int x = cell.x + 6;
        for (int i = 0; i < count; ++i)
        {
            auto value = colors.empty() ? theme.accent : Color(colors[i], theme.line);
            NimRect chip{x, cell.y + cell.h / 2 - 8, 16, 16};
            p.Fill(chip, theme.surface);
            p.Fill({chip.x, chip.y, 8, 8}, theme.line);
            p.Fill({chip.x + 8, chip.y + 8, 8, 8}, theme.line);
            WSPainter::RoundRect(p, chip, 3, value);
            p.Stroke(chip, Mix(theme.line, theme.muted, .35));
            x += 18;
        }
        Label(p, {x + 4, cell.y, cell.Right() - x - 28, cell.h}, label.empty() ? L"默认" : label,
              label.empty() ? theme.muted : theme.ink);
        WSPainter::Icon(p, {cell.Right() - 21, cell.y + cell.h / 2 - 8, 16, 16}, L"chevron-down", theme.muted);
        return true;
    }
    default:
        return false;
    }
}

bool WSTable::EditDelegate(int row, int column, const WSInput& e)
{
    using Kind = WSItemDelegate::Kind;
    auto editor = Delegate(row, column);
    if (!e.Click() || !Flag(L"editable", tag == L"WSPropertyGrid") || (tag == L"WSPropertyGrid" && column == 0))
    {
        return false;
    }
    if (editor.type == Kind::Check)
    {
        if (e.type != WSType::Double)
        {
            auto cells = Row(row);
            bool checked = column < int(cells.size()) && (cells[column] == L"true" || cells[column] == L"1");
            auto value = checked ? L"false" : L"true";
            const auto key = model_ ? model_->At(row).id : L"";
            if (UpdateCell(row, column, value))
            {
                Emit(L"edit", model_ ? model_->Locate(key) : row, value, column);
            }
        }
        return true;
    }
    if (editor.type == Kind::Number && editor.step > 0)
    {
        int direction = SpinHit(row, column, e);
        if (direction)
        {
            StepCell(direction);
            return true;
        }
    }
    const bool color = editor.type == Kind::Color || editor.type == Kind::ColorList;
    if (!color && editor.type != Kind::Choice)
    {
        return false;
    }
    auto cells = Row(row);
    auto value = column < int(cells.size()) ? cells[column] : L"";
    const int chips = std::clamp(int(Split(value).size()), 1, 3);
    if (color && e.x >= cells_[column].x + 6 + chips * 18 && e.x < cells_[column].Right() - 26)
    {
        return false;
    }
    auto weak = std::weak_ptr<WSTable>(std::static_pointer_cast<WSTable>(shared_from_this()));
    auto id = model_ ? model_->At(row).id : L"";
    auto anchor = cells_[column];
    const int top = bounds_.y + Header();
    anchor.y = top + (e.y - top) / theme.row * theme.row;
    auto choose = [weak, id, row, column, source = model_](int index, const std::wstring& next)
    {
        if (auto grid = weak.lock(); index >= 0 && grid && grid->model_ == source)
        {
            const int pos = source ? source->Locate(id) : row;
            if (grid->UpdateCell(pos, column, next))
            {
                grid->Publish({L"edit", source ? source->Locate(id) : pos, column, next});
            }
        }
    };
    if (color)
    {
        Emit(L"select", row, value, column);
        const auto chip = std::clamp((e.x - anchor.x - 6) / 18, 0, chips - 1);
        WSOverlay::ShowColors(shared_from_this(), anchor, value, editor.type == Kind::ColorList,
                              e.x >= anchor.Right() - 26 ? 0 : chip, editor.choices, std::move(choose));
    }
    else
    {
        auto labels =
            editor.choiceLabels.size() == editor.choices.size() ? editor.choiceLabels : editor.choices;
        auto current = std::find(editor.choices.begin(), editor.choices.end(), value);
        int initial = current == editor.choices.end() ? 0 : int(current - editor.choices.begin());
        auto commit = [choose, values = std::move(editor.choices)](int index, const std::wstring&)
        {
            if (index >= 0 && index < int(values.size()))
            {
                choose(index, values[index]);
            }
        };
        Emit(L"select", row, value, column);
        WSOverlay::Show(shared_from_this(), std::move(labels), std::move(commit), items[column], false,
                        std::max(180, anchor.w), anchor, initial);
    }
    return true;
}

std::wstring WSTable::SaveColumns() const
{
    std::wostringstream state;
    state << frozen_ << L' ' << items.size();
    for (size_t i = 0; i < items.size(); ++i)
    {
        state << L' ' << Width(int(i));
    }
    return state.str();
}

bool WSTable::RestoreColumns(const std::wstring& data)
{
    std::wistringstream stream(data);
    int frozen;
    size_t count;
    if (!(stream >> frozen >> count) || count != items.size() || frozen < 0 || size_t(frozen) > count)
    {
        return false;
    }
    std::vector<int> next(count);
    for (auto& size : next)
    {
        if (!(stream >> size) || size < 36 || size > 100000)
        {
            return false;
        }
    }
    widths_ = std::move(next);
    frozen_ = frozen;
    left_ = 0;
    Refresh();
    return true;
}

void WSTable::PaintArrows(NimCanvas& p, NimRect cell, const WSItemDelegate& editor,
                          const std::wstring& value) const
{
    auto current = Parse(value, editor.initial);
    auto r = cell.Inset(1, 1);
    const bool increase = current < editor.maximum;
    const bool decrease = current > editor.minimum;
    WSSpinArrows::Paint(p, r, theme, WSSpinArrows::Hit(r, mouseX_, mouseY_), 0, increase, decrease);
}

int WSTable::SpinHit(int row, int column, const WSInput& e) const
{
    if (column < 0 || column >= int(cells_.size()) || row < 0 || row != Id(RowAt(e.y)))
    {
        return 0;
    }
    auto cell = cells_[column];
    if (cell.w <= 0)
    {
        return 0;
    }
    cell.y = e.y - (e.y - bounds_.y - Header()) % theme.row;
    return WSSpinArrows::Hit(cell.Inset(1, 1), e.x, e.y);
}

// 输入尚未提交时直接在缓冲值上步进，不触发两次属性更新。
bool WSTable::StepCell(int direction)
{
    if (selected < 0 || selected >= count_ || column_ < 0 || !direction ||
        !Flag(L"editable", tag == L"WSPropertyGrid"))
    {
        return false;
    }
    const auto editor = Delegate(selected, column_);
    if (editor.type != WSItemDelegate::Kind::Number || editor.step <= 0 || editor.minimum > editor.maximum)
    {
        return false;
    }
    auto row = Row(selected);
    std::wstring previous = column_ < int(row.size()) ? row[column_] : L"";
    auto current = Parse(previous, editor.initial);
    if (editing_)
    {
        current = Parse(buffer_, current);
    }
    const double next = std::clamp(current + direction * editor.step, editor.minimum, editor.maximum);
    std::wostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::setprecision(14) << next;
    auto value = stream.str();
    auto index = selected;
    auto id = model_ ? model_->At(index).id : L"";
    editing_ = false;
    if (value == previous)
    {
        Emit(L"select", index, L"", column_);
    }
    else if (UpdateCell(index, column_, value))
    {
        Emit(L"edit", model_ ? model_->Locate(id) : index, value, column_);
    }
    else
    {
        Emit(L"invalid", index, value, column_);
    }
    return true;
}
