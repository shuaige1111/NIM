#include "WSTable.h"

#include <limits>
#include <numeric>

void WSTable::Load()
{
    if (items.empty()) {
        if (tag == L"WSPropertyGrid")
            items = {L"属性", L"值"};
        else if (tag == L"WSLogView")
            items = {L"级别", L"消息"};
        else if (tag == L"WSLayerTree")
            items = {L"图层"};
        else if (tag == L"WSNotificationCenter")
            items = {L"通知"};
    }
    widths_.clear();
    cells_.clear();
    for (auto& width : Split(Get(L"widths")))
        widths_.push_back(int(std::clamp(Parse(width, 120), 36., 2000.)));
    frozen_ = std::clamp(Integer(L"frozen"), 0, int(items.size()));
    std::vector<WSRow> rows;
    for (auto& row : Split(Get(L"rows"), L';'))
        rows.push_back(Split(row));
    SetRows(std::move(rows));
}

void WSTable::SetRows(std::vector<WSRow> rows)
{
    rows_ = std::move(rows);
    VirtualRows(rows_.size(), {});
}

void WSTable::VirtualRows(size_t count, WSReader reader)
{
    reader_ = std::move(reader);
    if (reader_)
        rows_.clear();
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
    return Flag(L"showheader", true) ? theme.row * (filtering_ || !filter_.empty() ? 2 : 1) : 0;
}

int WSTable::Page() const
{
    return std::max(1, (bounds_.h - Header()) / theme.row);
}

int WSTable::Depth(int id) const
{
    if (id < 0 || id >= int(rows_.size()) || rows_[id].empty())
        return 0;
    return int(std::min<size_t>(rows_[id][0].find_first_not_of(L'>'), rows_[id][0].size()));
}

// 虚拟模式由数据源执行筛选和排序，绘制过程只读可见行。
void WSTable::Rebuild()
{
    order_.clear();
    if (reader_)
        return;
    int hidden = -1;
    for (int id = 0; id < count_; ++id) {
        const auto& row = rows_[id];
        if (tag == L"WSLayerTree") {
            int depth = Depth(id);
            if (hidden >= 0 && depth > hidden)
                continue;
            hidden = folded_.count(id) ? depth : -1;
        }
        bool match = filter_.empty();
        for (int j = 0; !match && j < int(row.size()); ++j)
            match = (filterColumn_ < 0 || filterColumn_ == j) && row[j].find(filter_) != std::wstring::npos;
        if (match)
            order_.push_back(id);
    }
    if (sort_ >= 0 && tag != L"WSLayerTree") {
        auto cell = [&](int id) {
            return sort_ < int(rows_[id].size()) ? rows_[id][sort_] : std::wstring{};
        };
        std::stable_sort(order_.begin(), order_.end(), [&](int a, int b) {
            auto left = cell(a), right = cell(b);
            double x = Parse(left, std::numeric_limits<double>::infinity()),
                   y = Parse(right, std::numeric_limits<double>::infinity());
            if (x == y)
                return desc_ ? left > right : left < right;
            return desc_ ? x > y : x < y;
        });
    }
    Move(0);
}

void WSTable::Append(WSRow row)
{
    if (reader_)
        return;
    bool bottom = first_ + Page() >= Count();
    rows_.push_back(std::move(row));
    ++count_;
    if (filter_.empty() && sort_ < 0 && tag != L"WSLayerTree")
        order_.push_back(count_ - 1);
    else
        Rebuild();
    if (bottom && tag == L"WSLogView")
        first_ = std::max(0, Count() - Page());
    Refresh();
}

void WSTable::Filter(std::wstring value, int column)
{
    filter_ = std::move(value);
    filterColumn_ = column;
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
        return widths_[i];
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
        p.Fill({r.x, r.y, r.w, header}, theme.panel);
    if (header > h)
        Label(p, {r.x + 6, r.y + h, r.w - 10, h}, L"筛选   " + filter_ + (filtering_ ? L"│" : L""),
              theme.accent);
    cells_.assign(n, {});
    int x = r.x;
    for (int i = 0; i < n; ++i) {
        if (i >= frozen_ && i < left_)
            continue;
        cells_[i] = {x, r.y, Width(i), h};
        x += Width(i);
        if (!header)
            continue;
        auto suffix = i == sort_ ? (desc_ ? L"  ▾" : L"  ▴") : L"";
        auto cell = cells_[i];
        if (paintCell) {
            p.Save(cell);
            bool painted = paintCell(p, cell, -1, i, items[i] + suffix);
            p.Restore();
            if (painted)
                continue;
        }
        if (flat)
            p.Stroke(cells_[i], theme.line);
        Label(p, cell.Inset(3, 0), items[i] + suffix, theme.muted, flat ? 1 : 0, !flat);
        p.Fill({x - 1, r.y + 5, 1, h - 10}, theme.line);
    }
    if (!Count())
        Label(p, {r.x, top, r.w, h}, Get(L"emptytext", L"暂无数据"), theme.muted, 1);
    for (int i = first_; i < Count() && i <= first_ + Page(); ++i) {
        int id = Id(i), y = top + (i - first_) * h;
        auto row = Row(id);
        NimRect line{r.x, y, r.w, h};
        if (id == selected || line.Has(mouseX_, mouseY_))
            p.Fill(line, id == selected ? theme.tint : theme.panel);
        uint32_t color = theme.ink;
        if (tag == L"WSLogView" && !row.empty()) {
            if (row[0] == L"ERROR" || row[0] == L"错误")
                color = theme.error;
            if (row[0] == L"WARN" || row[0] == L"警告")
                color = theme.warning;
        }
        for (int j = 0; j < n; ++j) {
            auto a = cells_[j];
            if (a.w <= 0 || a.x >= r.Right())
                continue;
            a.y = y;
            auto s = j < int(row.size()) ? row[j] : L"";
            if (j == 0 && tag == L"WSLayerTree") {
                const auto parts = LayerParts(id, a);
                p.Save(a);
                DrawLayer(p, id, parts);
                p.Restore();
                a = parts.label;
                s.erase(0, Depth(id));
                if (checked_.count(id))
                    color = theme.muted;
            }
            if (j == 0 && tag == L"WSNotificationCenter")
                s = (checked_.count(id) ? L"    " : L"●  ") + s;
            if (id == selected && column_ == j && editing_) {
                p.Stroke(a, theme.accent);
                s = buffer_ + L"│";
            }
            if (paintCell && !(editing_ && id == selected && column_ == j)) {
                p.Save(a);
                bool painted = paintCell(p, a, id, j, s);
                p.Restore();
                if (painted)
                    continue;
            }
            Label(p, {a.x + 5, a.y, a.w - 10, a.h - 1}, s, color);
        }
        if (lines)
            p.Fill({r.x, y + h - 1, r.w, 1}, Mix(theme.surface, theme.line, .65));
    }
    if (Flag(L"frame"))
        p.Stroke(r, theme.line);
    if (Count() > Page()) {
        int length = std::max(1, r.Bottom() - top),
            height = std::max(9, int(double(length) * Page() / Count()));
        p.Fill({r.Right() - 5, top + int(double(length - height) * first_ / (Count() - Page())), 4, height},
               theme.muted);
    }
}

void WSTable::Finish(bool save)
{
    if (!editing_)
        return;
    editing_ = false;
    if (!save || selected < 0 || selected >= count_)
        return;
    if (!reader_) {
        auto& row = rows_[selected];
        if (column_ >= int(row.size()))
            row.resize(column_ + 1);
        row[column_] = buffer_;
        Rebuild();
    }
    Emit(L"edit", selected, buffer_, column_);
}

bool WSTable::Handle(const WSInput& e)
{
    if (e.type == WSType::Cancel || e.type == WSType::Release) {
        resize_ = -1;
        return true;
    }
    if (e.type == WSType::Blur) {
        Finish(true);
        filtering_ = false;
        return false;
    }
    if (e.type == WSType::Move && resize_ >= 0 && resize_ < int(widths_.size())) {
        widths_[resize_] = std::clamp(initial_ + e.x - x_, 36, 2000);
        return true;
    }
    if (e.type == WSType::Wheel) {
        if (e.shift)
            left_ = std::clamp(std::max(left_, frozen_) + e.delta, frozen_,
                               std::max(frozen_, int(items.size()) - 1));
        else
            Move(e.delta * 3);
        return true;
    }
    if (e.type == WSType::Key)
        return KeyInput(e);
    return PointerInput(e);
}

bool WSTable::KeyInput(const WSInput& e)
{
    if (editing_ || filtering_) {
        auto& s = editing_ ? buffer_ : filter_;
        if (e.key == WSKey::Escape || e.key == WSKey::Enter) {
            if (filtering_) {
                if (e.key == WSKey::Escape)
                    filter_.clear();
                filtering_ = false;
                Rebuild();
                Emit(L"filter", -1, filter_, filterColumn_);
            } else
                Finish(e.key == WSKey::Enter);
        } else {
            if (e.key == WSKey::Back && !s.empty())
                s.pop_back();
            else if (e.key == WSKey::SelectAll)
                s.clear();
            else
                s += e.text;
            if (filtering_) {
                first_ = 0;
                Rebuild();
            }
        }
        return true;
    }
    if (e.key == WSKey::Copy && copy) {
        std::wstring s;
        for (auto& value : Row(selected)) {
            if (!s.empty())
                s += L'\t';
            s += value;
        }
        copy(s);
        return true;
    }
    if ((e.key == WSKey::Down || e.key == WSKey::Up) && Count()) {
        int i = reader_ ? selected : int(std::find(order_.begin(), order_.end(), selected) - order_.begin());
        if (i == Count())
            i = -1;
        i = std::clamp(i + (e.key == WSKey::Down ? 1 : -1), 0, Count() - 1);
        selected = Id(i);
        first_ = std::clamp(first_, std::max(0, i - Page() + 1), i);
        Emit(L"select", selected);
        return true;
    }
    return false;
}

// 表头和数据区沿用本帧的列坐标，冻结列和横向滚动无需重新换算。
bool WSTable::PointerInput(const WSInput& e)
{
    if (!e.Click() && e.type != WSType::Context)
        return false;
    Finish(true);
    int j = 0;
    while (j < int(cells_.size()) && !cells_[j].Has(e.x, bounds_.y))
        ++j;
    if (j == int(cells_.size()))
        return false;
    if (e.y < bounds_.y + Header()) {
        if (headerHit && e.y < bounds_.y + theme.row) {
            auto command = headerHit(cells_[j], j, e);
            if (!command.empty()) {
                Emit(L"header", selected, command, j);
                return true;
            }
        }
        if (e.type == WSType::Context || e.y >= bounds_.y + theme.row) {
            filtering_ = true;
            filterColumn_ = j;
            return true;
        }
        if (cells_[j].Right() - e.x <= 5) {
            while (int(widths_.size()) <= j)
                widths_.push_back(Width(int(widths_.size())));
            resize_ = j;
            x_ = e.x;
            initial_ = widths_[j];
            return true;
        }
        desc_ = j == sort_ && !desc_;
        sort_ = j;
        Rebuild();
        Emit(L"sort", -1, desc_ ? L"desc" : L"asc", j);
        return true;
    }
    filtering_ = false;
    selected = Id(first_ + (e.y - bounds_.y - Header()) / theme.row);
    column_ = j;
    if (selected < 0)
        return false;
    if (tag == L"WSLayerTree" && j == 0 && e.Click()) {
        auto cell = cells_[j];
        cell.y = bounds_.y + Header() + (e.y - bounds_.y - Header()) / theme.row * theme.row;
        if (ToggleLayer(selected, cell, e))
            return true;
    }
    if (tag == L"WSNotificationCenter")
        checked_.insert(selected);
    if (e.type == WSType::Double && Flag(L"editable", tag == L"WSPropertyGrid") &&
        (tag != L"WSPropertyGrid" || j > 0)) {
        auto row = Row(selected);
        editing_ = true;
        buffer_ = j < int(row.size()) ? row[j] : L"";
    }
    Emit(e.type == WSType::Context ? L"context" : L"select", selected, L"", j);
    return true;
}
