#include "WSTable.h"
#include "WSSpinArrows.h"

#include <limits>
#include <numeric>

void WSTable::Load()
{
    if (items.empty())
    {
        if (tag == L"WSPropertyGrid")
        {
            items = {L"属性", L"值"};
        }
        else if (tag == L"WSLogView")
        {
            items = {L"级别", L"消息"};
        }
        else if (IsTree())
        {
            items = {L"图层"};
        }
        else if (tag == L"WSNotificationCenter")
        {
            items = {L"通知"};
        }
    }
    LoadColumnLayout();
    std::vector<WSRow> rows;
    for (auto& row : Split(Get(L"rows"), L';'))
    {
        rows.push_back(Split(row));
    }
    SetRows(std::move(rows));
}

void WSTable::LoadColumnLayout()
{
    widths_.clear();
    cells_.clear();
    for (auto& width : Split(Get(L"widths")))
    {
        widths_.push_back(int(std::clamp(Parse(width, 120), 36., 2000.)));
    }
    frozen_ = std::clamp(Integer(L"frozen"), 0, int(items.size()));
    frozenRows_ = std::max(0, Integer(L"frozenrows"));
    headers_ = Split(Get(L"headers"));
}

// 更新列和外观时保留应用绑定的模型、筛选状态和记录选择。
bool WSTable::UpdateProperty(const std::wstring& key, const std::wstring& value)
{
    if (key == L"items")
    {
        items = Split(value);
        column_ = std::clamp(column_, 0, std::max(0, int(items.size()) - 1));
        sort_ = sort_ < int(items.size()) ? sort_ : -1;
        left_ = 0;
        editing_ = false;
        LoadColumnLayout();
        Rebuild();
        return true;
    }
    if (key == L"widths")
    {
        widths_.clear();
        for (const auto& width : Split(value))
        {
            widths_.push_back(int(std::clamp(Parse(width, 120), 36., 2000.)));
        }
        cells_.clear();
        return true;
    }
    if (key == L"headers")
    {
        headers_ = Split(value);
    }
    else if (key == L"frozen")
    {
        frozen_ = std::clamp(Integer(key), 0, int(items.size()));
        left_ = 0;
    }
    else if (key == L"frozenrows")
    {
        frozenRows_ = std::max(0, Integer(key));
    }
    else if (key != L"showheader" && key != L"cellselection" && key != L"sortable" && key != L"filterable" &&
             key != L"editonclick" && key != L"selectonedit" && key != L"allowempty" && key != L"allowpaste")
    {
        return false;
    }
    Move(0);
    return true;
}

void WSTable::SetRows(std::vector<WSRow> rows)
{
    rows_ = std::move(rows);
    VirtualRows(rows_.size(), {});
}

void WSTable::VirtualRows(size_t count, WSReader reader)
{
    modelChange_.Disconnect();
    selectionChange_.Disconnect();
    model_.reset();
    selection_.reset();
    treeIds_.clear();
    merges_.clear();
    selecting_ = rangeActive_ = false;
    anchorRow_ = anchorColumn_ = -1;
    reader_ = std::move(reader);
    if (reader_)
    {
        rows_.clear();
    }
    count_ = int(std::min<size_t>(reader_ ? count : rows_.size(), 100000000));
    first_ = left_ = column_ = 0;
    selected = sort_ = -1;
    editing_ = filtering_ = false;
    checked_.clear();
    locked_.clear();
    folded_.clear();
    Rebuild();
    Refresh();
}

int WSTable::Count() const
{
    return reader_ ? count_ : int(order_.size());
}

int WSTable::Id(int i) const
{
    return i < 0 || i >= Count() ? -1 : reader_ ? i : order_[i];
}

WSTable::WSRow WSTable::Row(int id) const
{
    return id < 0 || id >= count_ ? WSRow{} : reader_ ? reader_(id) : rows_[id];
}

int WSTable::Header() const
{
    return Flag(L"showheader", true)
               ? theme.row * (1 + int(!headers_.empty()) + int(filtering_ || !filter_.empty()))
               : 0;
}

int WSTable::Page() const
{
    return std::max(1, (bounds_.h - Header()) / theme.row);
}

int WSTable::Depth(int id) const
{
    if (id < 0 || id >= int(rows_.size()) || rows_[id].empty())
    {
        return 0;
    }
    return int(std::min<size_t>(rows_[id][0].find_first_not_of(L'>'), rows_[id][0].size()));
}

// 虚拟模式由数据源执行筛选和排序，绘制过程只读可见行。
void WSTable::Rebuild()
{
    order_.clear();
    rangeActive_ = selecting_ = false;
    anchorRow_ = -1;
    if (reader_)
    {
        return;
    }
    int hidden = -1;
    for (int id = 0; id < count_; ++id)
    {
        const auto& row = rows_[id];
        if (IsTree())
        {
            int depth = Depth(id);
            if (hidden >= 0 && depth > hidden)
            {
                continue;
            }
            hidden = folded_.count(id) ? depth : -1;
        }
        bool match = filter_.empty();
        for (int j = 0; !match && j < int(row.size()); ++j)
        {
            match = (filterColumn_ < 0 || filterColumn_ == j) && row[j].find(filter_) != std::wstring::npos;
        }
        if (match)
        {
            order_.push_back(id);
        }
    }
    if (sort_ >= 0 && !IsTree())
    {
        auto cell = [&](int id)
        {
            return sort_ < int(rows_[id].size()) ? rows_[id][sort_] : std::wstring{};
        };
        std::stable_sort(order_.begin(), order_.end(),
                         [&](int a, int b)
                         {
                             auto left = cell(a), right = cell(b);
                             double x = Parse(left, std::numeric_limits<double>::infinity()),
                                    y = Parse(right, std::numeric_limits<double>::infinity());
                             if (x == y)
                             {
                                 return desc_ ? left > right : left < right;
                             }
                             return desc_ ? x > y : x < y;
                         });
    }
    Move(0);
}

void WSTable::Append(WSRow row)
{
    if (reader_ || model_)
    {
        return;
    }
    bool bottom = first_ + Page() >= Count();
    rows_.push_back(std::move(row));
    ++count_;
    if (filter_.empty() && sort_ < 0 && !IsTree())
    {
        order_.push_back(count_ - 1);
    }
    else
    {
        Rebuild();
    }
    if (bottom && tag == L"WSLogView")
    {
        first_ = std::max(0, Count() - Page());
    }
    Refresh();
}

void WSTable::Filter(std::wstring value, int column)
{
    filter_ = std::move(value);
    filterColumn_ = column;
    if (auto proxy = std::dynamic_pointer_cast<WSSortFilterModel>(model_))
    {
        proxy->Filter(filter_, column);
    }
    first_ = 0;
    Rebuild();
    Refresh();
}

void WSTable::Move(int delta)
{
    first_ = std::clamp(first_ + delta, 0, std::max(0, Count() - Page()));
}

int WSTable::Width(int i) const
{
    if (i < int(widths_.size()))
    {
        return widths_[i];
    }
    return std::max(78, (bounds_.w - 6) / std::max(1, int(items.size())));
}

void WSTable::Draw(NimCanvas& p)
{
    auto r = bounds_;
    const int header = Header();
    const bool lines = Flag(L"rowlines", true);
    const bool flat = Get(L"theme") == L"office";
    int h = theme.row, n = int(items.size()), top = r.y + header;
    Move(0);
    if (header)
    {
        p.Fill({r.x, r.y, r.w, header}, theme.panel);
    }
    const int group = header && !headers_.empty() ? h : 0;
    if (header > group + h)
    {
        Label(p, {r.x + 6, r.y + group + h, r.w - 10, h}, L"筛选   " + filter_ + (filtering_ ? L"│" : L""),
              theme.accent);
    }
    cells_.assign(n, {});
    int x = r.x;
    for (int i = 0; i < n; ++i)
    {
        if (i >= frozen_ && i < left_)
        {
            continue;
        }
        cells_[i] = {x, r.y + group, Width(i), h};
        x += Width(i);
        if (!header)
        {
            continue;
        }
        auto suffix = i == sort_ ? (desc_ ? L"  ▾" : L"  ▴") : L"";
        auto cell = cells_[i];
        if (paintCell)
        {
            p.Save(cell);
            bool painted = paintCell(p, cell, -1, i, items[i] + suffix);
            p.Restore();
            if (painted)
            {
                continue;
            }
        }
        if (flat)
        {
            p.Stroke(cells_[i], theme.line);
        }
        Label(p, cell.Inset(3, 0), items[i] + suffix, theme.muted, flat ? 1 : 0, !flat);
        p.Fill({x - 1, r.y + group + 5, 1, h - 10}, theme.line);
    }
    if (group)
    {
        GroupHeaders(p);
    }
    if (!Count())
    {
        Label(p, {r.x, top, r.w, h}, Get(L"emptytext", L"暂无数据"), theme.muted, 1);
    }
    const int pinned = Pinned();
    const int cursor = rangeActive_ ? VisualRow(selected) : -1;
    for (int pos = 0; pos <= Page(); ++pos)
    {
        const int i = pos < pinned ? pos : first_ + pos;
        if (i >= Count())
        {
            break;
        }
        int id = Id(i), y = top + pos * h;
        auto row = Row(id);
        NimRect line{r.x, y, r.w, h};
        const bool active = selection_ && model_ ? selection_->Contains(model_->At(id).id) : id == selected;
        if (!rangeActive_ && (active || line.Has(mouseX_, mouseY_)))
        {
            p.Fill(line, active ? theme.tint : theme.panel);
        }
        uint32_t color = theme.ink;
        if (tag == L"WSLogView" && !row.empty())
        {
            if (row[0] == L"ERROR" || row[0] == L"错误")
            {
                color = theme.error;
            }
            if (row[0] == L"WARN" || row[0] == L"警告")
            {
                color = theme.warning;
            }
        }
        for (int j = 0; j < n; ++j)
        {
            auto a = cells_[j];
            if (a.w <= 0 || a.x >= r.Right())
            {
                continue;
            }
            a.y = y;
            int span = Span(id, j);
            if (span > 1)
            {
                const int end = j + span - 1;
                a.w = cells_[end].Right() - a.x;
            }
            const int start = j;
            j += span - 1;
            if (rangeActive_ && i >= std::min(cursor, anchorRow_) && i <= std::max(cursor, anchorRow_) &&
                start <= std::max(column_, anchorColumn_) && j >= std::min(column_, anchorColumn_))
            {
                p.Fill(a, theme.tint);
                if (id == selected && start == column_)
                {
                    p.Stroke(a, theme.accent);
                }
            }
            auto s = start < int(row.size()) ? row[start] : L"";
            if (start == 0 && IsTree())
            {
                const auto parts = LayerParts(id, a);
                p.Save(a);
                DrawLayer(p, id, parts);
                p.Restore();
                a = parts.label;
                s.erase(0, Depth(id));
                if (checked_.count(id))
                {
                    color = theme.muted;
                }
            }
            if (start == 0 && tag == L"WSNotificationCenter")
            {
                s = (checked_.count(id) ? L"    " : L"●  ") + s;
            }
            if (id == selected && column_ == start && editing_)
            {
                p.Fill(a, replace_ ? theme.tint : theme.surface);
                p.Stroke(a, theme.accent);
                s = buffer_;
                if (!replace_)
                {
                    s.insert(std::min(cursor_, s.size()), L"│");
                }
                auto field = a.Inset(5, 1);
                auto editor = Delegate(id, start);
                if (editor.type == WSItemDelegate::Kind::Number && editor.step > 0)
                {
                    PaintArrows(p, a, editor, buffer_);
                    field.w -= WSSpinArrows::Width(a);
                }
                if (field.w > 0)
                {
                    p.Save(field);
                    auto offset =
                        replace_ ? 0 : std::max(0, p.Width(s.substr(0, cursor_ + 1), theme.font) - field.w + 3);
                    Label(p,
                          {field.x - offset, field.y, std::max(field.w, p.Width(s, theme.font) + 8), field.h},
                          s);
                    p.Restore();
                }
                continue;
            }
            if (paintCell && !(editing_ && id == selected && column_ == start))
            {
                p.Save(a);
                bool painted = paintCell(p, a, id, start, s);
                p.Restore();
                if (painted)
                {
                    continue;
                }
            }
            if (!(editing_ && id == selected && column_ == start) && DrawDelegate(p, a, id, start, s))
            {
                continue;
            }
            Label(p, {a.x + 5, a.y, a.w - 10, a.h - 1}, s, color);
        }
        if (pinned && pos == pinned - 1)
        {
            p.Fill({r.x, y + h - 2, r.w, 2}, theme.accent);
        }
        else if (lines)
        {
            p.Fill({r.x, y + h - 1, r.w, 1}, Mix(theme.surface, theme.line, .65));
        }
    }
    if (Flag(L"frame"))
    {
        p.Stroke(r, theme.line);
    }
    if (Count() > Page())
    {
        top += pinned * h;
        int length = std::max(1, r.Bottom() - top),
            height = std::max(9, int(double(length) * (Page() - pinned) / (Count() - pinned)));
        p.Fill({r.Right() - 5, top + int(double(length - height) * first_ / (Count() - Page())), 4, height},
               theme.muted);
    }
}

void WSTable::Finish(bool save)
{
    if (!editing_)
    {
        return;
    }
    editing_ = false;
    if (!save || selected < 0 || selected >= count_ || buffer_ == originalText_)
    {
        return;
    }
    int row = selected;
    const auto id = model_ ? model_->At(row).id : L"";
    if (UpdateCell(row, column_, buffer_))
    {
        Emit(L"edit", model_ ? model_->Locate(id) : row, buffer_, column_);
    }
    else
    {
        Emit(L"invalid", row, buffer_, column_);
    }
}

bool WSTable::Handle(const WSInput& e)
{
    if (e.type == WSType::Cancel || e.type == WSType::Release)
    {
        resize_ = -1;
        selecting_ = false;
        return true;
    }
    if (e.type == WSType::Blur)
    {
        Finish(true);
        filtering_ = false;
        return false;
    }
    if (e.type == WSType::Move && resize_ >= 0 && resize_ < int(widths_.size()))
    {
        widths_[resize_] = std::clamp(initial_ + e.x - x_, 36, 2000);
        return true;
    }
    if (selecting_ && e.type == WSType::Move)
    {
        const int row = RowAt(e.y);
        int column = ColumnAt(Id(row), e.x);
        if (row >= 0 && column >= 0 && (row != anchorRow_ || column != anchorColumn_ || rangeActive_))
        {
            SelectRange(anchorRow_, anchorColumn_, row, column);
        }
        return true;
    }
    if (e.type == WSType::Wheel)
    {
        if (e.shift)
        {
            left_ = std::clamp(std::max(left_, frozen_) + e.delta, frozen_,
                               std::max(frozen_, int(items.size()) - 1));
        }
        else
        {
            Move(e.delta * 3);
        }
        return true;
    }
    if (e.type == WSType::Key)
    {
        return KeyInput(e);
    }
    return PointerInput(e);
}

bool WSTable::KeyInput(const WSInput& e)
{
    if ((e.key == WSKey::Up || e.key == WSKey::Down) && !filtering_ &&
        (editing_ || (Flag(L"editonclick") && !e.ctrl && !e.shift)) && StepCell(e.key == WSKey::Up ? 1 : -1))
    {
        return true;
    }
    if (editing_)
    {
        return EditKey(e);
    }
    if (filtering_)
    {
        if (e.key == WSKey::Escape || e.key == WSKey::Enter)
        {
            if (e.key == WSKey::Escape)
            {
                filter_.clear();
            }
            filtering_ = false;
            Filter(filter_, filterColumn_);
            Emit(L"filter", -1, filter_, filterColumn_);
            return true;
        }
        if (e.key == WSKey::Back && !filter_.empty())
        {
            filter_.pop_back();
        }
        else if (e.key == WSKey::SelectAll)
        {
            filter_.clear();
        }
        else
        {
            filter_ += e.text;
        }
        Filter(filter_, filterColumn_);
        return true;
    }
    if (e.key == WSKey::Copy && copy && selected >= 0)
    {
        copy(CopyRange());
        return true;
    }
    if (e.key == WSKey::Paste && selected >= 0 && Flag(L"allowpaste", true))
    {
        bool ok = PasteRange(e.text);
        Emit(ok ? L"paste" : L"invalid", selected, L"", column_);
        return true;
    }
    if (Flag(L"cellselection") && e.key == WSKey::SelectAll && Count() && !items.empty())
    {
        SelectRange(0, 0, Count() - 1, int(items.size()) - 1);
        return true;
    }
    if ((e.key == WSKey::Down || e.key == WSKey::Up) && Count())
    {
        int i = reader_ ? selected : int(std::find(order_.begin(), order_.end(), selected) - order_.begin());
        if (i == Count())
        {
            i = -1;
        }
        i = std::clamp(i + (e.key == WSKey::Down ? 1 : -1), 0, Count() - 1);
        if (e.shift && Flag(L"cellselection") && anchorRow_ >= 0)
        {
            SelectRange(anchorRow_, anchorColumn_, i, column_);
        }
        else
        {
            selected = Id(i);
            anchorRow_ = i;
            anchorColumn_ = column_;
            rangeActive_ = false;
            SelectRecord(e.ctrl);
        }
        if (i >= Pinned())
        {
            first_ = std::clamp(first_, std::max(0, i - Page() + 1), i - Pinned());
        }
        Emit(L"select", selected);
        return true;
    }
    return false;
}

// 表头和数据区沿用本帧的列坐标，冻结列和横向滚动无需重新换算。
bool WSTable::PointerInput(const WSInput& e)
{
    if (!e.Click() && e.type != WSType::Context)
    {
        return false;
    }
    if (editing_ && e.Click() && StepCell(SpinHit(selected, column_, e)))
    {
        return true;
    }
    Finish(true);
    int row = RowAt(e.y);
    int j = ColumnAt(Id(row), e.x);
    if (j < 0)
    {
        return false;
    }
    if (e.y < bounds_.y + Header())
    {
        if (e.y < cells_[j].y)
        {
            return true;
        }
        if (headerHit && e.y < cells_[j].Bottom())
        {
            auto command = headerHit(cells_[j], j, e);
            if (!command.empty())
            {
                Emit(L"header", selected, command, j);
                return true;
            }
        }
        if (e.type == WSType::Context || e.y >= cells_[j].Bottom())
        {
            if (!Flag(L"filterable", true))
            {
                return true;
            }
            filtering_ = true;
            filterColumn_ = j;
            return true;
        }
        if (cells_[j].Right() - e.x <= 5)
        {
            while (int(widths_.size()) <= j)
            {
                widths_.push_back(Width(int(widths_.size())));
            }
            resize_ = j;
            x_ = e.x;
            initial_ = widths_[j];
            return true;
        }
        if (!Flag(L"sortable", true))
        {
            return true;
        }
        desc_ = j == sort_ && !desc_;
        sort_ = j;
        if (auto proxy = std::dynamic_pointer_cast<WSSortFilterModel>(model_))
        {
            proxy->Sort(j, desc_);
        }
        Rebuild();
        Emit(L"sort", -1, desc_ ? L"desc" : L"asc", j);
        return true;
    }
    filtering_ = false;
    if (e.shift && Flag(L"cellselection") && anchorRow_ >= 0 && row >= 0)
    {
        SelectRange(anchorRow_, anchorColumn_, row, j);
        return true;
    }
    rangeActive_ = false;
    anchorRow_ = row;
    anchorColumn_ = j;
    selected = Id(row);
    column_ = j;
    if (selected < 0)
    {
        return false;
    }
    SelectRecord(e.ctrl);
    if (selected < 0)
    {
        return true;
    }
    if (EditDelegate(selected, j, e))
    {
        return true;
    }
    selecting_ = e.type == WSType::Press && Flag(L"cellselection");
    if (IsTree() && j == 0 && e.Click())
    {
        auto cell = cells_[j];
        cell.y = bounds_.y + Header() + (e.y - bounds_.y - Header()) / theme.row * theme.row;
        if (ToggleLayer(selected, cell, e))
        {
            return true;
        }
    }
    if (tag == L"WSNotificationCenter")
    {
        checked_.insert(selected);
    }
    if ((e.type == WSType::Double || (e.type == WSType::Press && Flag(L"editonclick"))) &&
        Flag(L"editable", tag == L"WSPropertyGrid") && (tag != L"WSPropertyGrid" || j > 0))
    {
        auto row = Row(selected);
        if (Delegate(selected, j).type == WSItemDelegate::Kind::ReadOnly)
        {
            return true;
        }
        editing_ = true;
        buffer_ = j < int(row.size()) ? row[j] : L"";
        if (j == 0 && IsTree())
        {
            buffer_.erase(0, Depth(selected));
        }
        originalText_ = buffer_;
        cursor_ = buffer_.size();
        replace_ = Flag(L"selectonedit");
    }
    Emit(e.type == WSType::Context ? L"context" : L"select", selected, L"", j);
    return true;
}

void WSTable::ClearRowDelegates()
{
    editors_.clear();
    InvalidatePaint(bounds_);
}

void WSTable::ScrollToRow(int index)
{
    const int row = VisualRow(index);
    if (row >= Pinned())
    {
        first_ = std::clamp(first_, std::max(0, row - Page() + 1), row - Pinned());
        InvalidatePaint(bounds_);
    }
}

// 第一次输入替换选中内容。方向键取消全选并移动光标，Esc 保留原值。
bool WSTable::EditKey(const WSInput& e)
{
    if (e.key == WSKey::Escape || e.key == WSKey::Enter)
    {
        Finish(e.key == WSKey::Enter);
        return true;
    }
    if (e.key == WSKey::Copy && copy)
    {
        copy(buffer_);
        return true;
    }
    if (e.key == WSKey::SelectAll)
    {
        replace_ = true;
        return true;
    }
    if (e.key == WSKey::Left || e.key == WSKey::Right || e.key == WSKey::Home || e.key == WSKey::End)
    {
        if (e.key == WSKey::Home || (replace_ && e.key == WSKey::Left))
        {
            cursor_ = 0;
        }
        else if (e.key == WSKey::End || (replace_ && e.key == WSKey::Right))
        {
            cursor_ = buffer_.size();
        }
        else if (e.key == WSKey::Left && cursor_)
        {
            --cursor_;
        }
        else if (e.key == WSKey::Right && cursor_ < buffer_.size())
        {
            ++cursor_;
        }
        replace_ = false;
        return true;
    }
    if (!e.text.empty() || e.key == WSKey::Back || e.key == WSKey::Delete)
    {
        const bool selectedAll = replace_;
        if (replace_)
        {
            buffer_.clear();
            cursor_ = 0;
            replace_ = false;
        }
        if (!e.text.empty())
        {
            buffer_.insert(cursor_, e.text);
            cursor_ += e.text.size();
        }
        else if (!selectedAll && e.key == WSKey::Back && cursor_ > 0)
        {
            buffer_.erase(--cursor_, 1);
        }
        else if (!selectedAll && e.key == WSKey::Delete && cursor_ < buffer_.size())
        {
            buffer_.erase(cursor_, 1);
        }
    }
    return true;
}
