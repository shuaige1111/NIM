#include "WSSchedule.h"

void WSRuler::Load()
{
    SetRange(Number(L"min"), Number(L"max", 100));
    SetMarker(Number(L"value"));
}

void WSRuler::SetRange(double from, double to)
{
    if (to > from && std::isfinite(to - from))
    {
        from_ = from;
        to_ = to;
        InvalidatePaint(bounds_);
    }
}

void WSRuler::SetMarker(double position)
{
    if (std::isfinite(position))
    {
        marker_ = position;
        InvalidatePaint(bounds_);
    }
}

void WSRuler::Draw(NimCanvas& p)
{
    int divisions = std::clamp(Integer(L"divisions", 10), 1, 100);
    int span = std::max(1, bounds_.w - 1);
    for (int i = 0; i <= divisions * 5; ++i)
    {
        int x = bounds_.x + span * i / (divisions * 5);
        bool major = i % 5 == 0;
        int h = major ? 10 : 5;
        p.Fill({x, bounds_.Bottom() - h, 1, h}, major ? theme.muted : theme.line);
        if (major)
        {
            int width = span / divisions;
            int label = std::clamp(x - width / 2, bounds_.x, bounds_.Right() - width);
            Label(p, {label, bounds_.y, width, bounds_.h - 10},
                  Format(from_ + (to_ - from_) * (double(i) / (divisions * 5)), Integer(L"precision")),
                  theme.muted,
                  i == 0               ? 0
                  : i == divisions * 5 ? 2
                                       : 1);
        }
    }
    if (marker_ >= from_ && marker_ <= to_)
    {
        int x = bounds_.x + int((marker_ - from_) / (to_ - from_) * span);
        p.Fill({x - 1, bounds_.y, 2, bounds_.h}, theme.accent);
    }
}

bool WSRuler::Handle(const WSInput& e)
{
    if (e.Click())
    {
        dragging_ = true;
    }
    if (e.type == WSType::Cancel || e.type == WSType::Blur || e.type == WSType::Release)
    {
        dragging_ = false;
    }
    if (dragging_ && (e.Click() || e.type == WSType::Move))
    {
        double ratio = std::clamp(double(e.x - bounds_.x) / std::max(1, bounds_.w - 1), 0., 1.);
        SetMarker(from_ + ratio * (to_ - from_));
        Emit(L"change", -1, Format(marker_), -1, marker_);
        return true;
    }
    return false;
}

void WSMinimap::Load()
{
    SetViewport(Number(L"viewx", Number(L"x")), Number(L"viewy", Number(L"y")), Number(L"viewwidth", .5),
                Number(L"viewheight", .5));
}

void WSMinimap::SetViewport(double x, double y, double width, double height)
{
    if (std::isfinite(x) && std::isfinite(y) && std::isfinite(width) && std::isfinite(height))
    {
        w_ = std::clamp(width, .01, 1.);
        h_ = std::clamp(height, .01, 1.);
        x_ = std::clamp(x, 0., 1. - w_);
        y_ = std::clamp(y, 0., 1. - h_);
        InvalidatePaint(bounds_);
    }
}

void WSMinimap::Draw(NimCanvas& p)
{
    auto area = bounds_;
    p.Fill(area, theme.panel);
    if (preview)
    {
        preview(p, area);
    }
    NimRect view{area.x + int(x_ * area.w), area.y + int(y_ * area.h), std::max(1, int(w_ * area.w)),
                 std::max(1, int(h_ * area.h))};
    p.Fill(view, (theme.accent & 0xffffffu) | 0x2b000000);
    p.Stroke(view, theme.accent);
}

bool WSMinimap::Handle(const WSInput& e)
{
    if (e.type == WSType::Release || e.type == WSType::Blur || e.type == WSType::Cancel)
    {
        dragging_ = false;
        return false;
    }
    double x = double(e.x - bounds_.x) / std::max(1, bounds_.w);
    double y = double(e.y - bounds_.y) / std::max(1, bounds_.h);
    if (e.Click())
    {
        dragging_ = true;
        grabX_ = x >= x_ && x <= x_ + w_ ? x - x_ : w_ / 2;
        grabY_ = y >= y_ && y <= y_ + h_ ? y - y_ : h_ / 2;
    }
    if (!dragging_ || (!e.Click() && e.type != WSType::Move))
    {
        return false;
    }
    SetViewport(x - grabX_, y - grabY_, w_, h_);
    Emit(L"view", -1, L"", -1, x_, y_);
    auto callback = moved;
    if (callback)
    {
        callback(x_, y_, w_, h_);
    }
    return true;
}

void WSGanttChart::Load()
{
    SetRange(Number(L"min"), Number(L"max", 30));
    std::vector<Task> tasks;
    for (const auto& item : Split(Get(L"tasks"), L';'))
    {
        auto fields = Split(item);
        if (fields.size() >= 3)
        {
            tasks.push_back({fields[0], Parse(fields[1], 0), Parse(fields[2], 1),
                             fields.size() > 3 ? Parse(fields[3], 0) : 0});
        }
    }
    SetTasks(std::move(tasks));
}

bool WSGanttChart::SetTasks(std::vector<Task> tasks)
{
    for (auto& item : tasks)
    {
        if (!(item.start < item.end) || !std::isfinite(item.end - item.start) || !std::isfinite(item.progress))
        {
            return false;
        }
        item.progress = std::clamp(item.progress, 0., 1.);
    }
    tasks_ = std::move(tasks);
    first_ = part_ = 0;
    selected = -1;
    InvalidatePaint(bounds_);
    return true;
}

void WSGanttChart::SetRange(double from, double to)
{
    if (to > from && std::isfinite(to - from))
    {
        from_ = from;
        to_ = to;
        InvalidatePaint(bounds_);
    }
}

int WSGanttChart::Left() const
{
    return bounds_.x + std::clamp(Integer(L"labelwidth", 120), 0, bounds_.w / 2);
}

int WSGanttChart::X(double value) const
{
    return Left() + int(std::clamp((value - from_) / (to_ - from_), -1., 2.) * (bounds_.Right() - Left()));
}

void WSGanttChart::Draw(NimCanvas& p)
{
    const int h = theme.row;
    const int width = bounds_.Right() - Left();
    int count = std::clamp(width / 65, 1, 20);
    p.Fill({bounds_.x, bounds_.y, bounds_.w, h}, theme.panel);
    Label(p, {bounds_.x + 8, bounds_.y, Left() - bounds_.x - 10, h}, Get(L"title", L"任务"), theme.muted);
    for (int i = 0; i < count; ++i)
    {
        const int x = Left() + i * width / count;
        Label(p, {x + 6, bounds_.y, width / count - 6, h}, Format(from_ + (to_ - from_) * i / count, 1),
              theme.muted);
        p.Fill({x, bounds_.y + h, 1, bounds_.h - h}, theme.line);
    }
    for (int i = first_; i < int(tasks_.size()) && i - first_ < bounds_.h / h; ++i)
    {
        const auto& task = tasks_[i];
        int y = bounds_.y + (i - first_ + 1) * h;
        Label(p, {bounds_.x + 8, y, Left() - bounds_.x - 10, h}, task.name,
              selected == i ? theme.accent : theme.ink);
        p.Save({Left(), y, width, h});
        NimRect bar{X(task.start), y + 6, X(task.end) - X(task.start), h - 12};
        if (bar.w > 0)
        {
            WSPainter::RoundRect(p, bar, 5, Mix(theme.surface, theme.accent, .24));
            if (selected == i)
            {
                p.Stroke(bar, theme.accent);
            }
            bar.w = int(bar.w * task.progress);
            WSPainter::RoundRect(p, bar, 5, theme.accent);
        }
        p.Restore();
    }
}

// 左右端点调整工期，中段平移。只有显式开启编辑时才改变数据。
bool WSGanttChart::Handle(const WSInput& e)
{
    if (e.type == WSType::Wheel)
    {
        first_ = std::clamp(first_ + e.delta, 0,
                            std::max(0, int(tasks_.size()) - std::max(1, bounds_.h / theme.row - 1)));
        return true;
    }
    if (e.Click())
    {
        int row = first_ + (e.y - bounds_.y) / theme.row - 1;
        if (row < first_ || row >= int(tasks_.size()))
        {
            return false;
        }
        selected = row;
        original_ = tasks_[selected];
        Emit(L"select", selected, original_.name, -1, original_.start, original_.end);
        if (Flag(L"editable") && e.x >= Left() && e.x >= X(original_.start) && e.x <= X(original_.end))
        {
            grab_ = e.x;
            part_ = e.x - X(original_.start) <= 5 ? 1 : X(original_.end) - e.x <= 5 ? 2 : 3;
        }
        return true;
    }
    if (!part_ || selected < 0 || selected >= int(tasks_.size()))
    {
        return false;
    }
    auto& task = tasks_[selected];
    if (e.type == WSType::Move)
    {
        const double step = std::max(.000001, Number(L"step", 1));
        const double units = (to_ - from_) / std::max(1, bounds_.Right() - Left());
        const double diff = step * std::round((e.x - grab_) * units / step);
        auto first = original_.start + (part_ == 2 ? 0 : diff);
        auto last = original_.end + (part_ == 1 ? 0 : diff);
        if (first < last && std::isfinite(last - first))
        {
            task.start = first;
            task.end = last;
            Emit(L"preview", selected, task.name, -1, first, last);
        }
    }
    else if (e.type == WSType::Release)
    {
        part_ = 0;
        Emit(L"commit", selected, task.name, -1, task.start, task.end);
    }
    else if (e.type == WSType::Blur || e.type == WSType::Cancel)
    {
        part_ = 0;
        task = original_;
    }
    return true;
}
