#include "WSDisplay.h"

void WSDisplay::Load()
{
    start_ = WSClock::now();
    hidden_ = false;
    values_.clear();
    for (auto& value : Split(Get(L"data"), L','))
    {
        values_.push_back(Parse(value, 0));
    }
}

bool WSDisplay::Tick(WSClock::time_point now)
{
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start_).count();
    if (tag == L"WSToast")
    {
        if (Integer(L"duration", 3200) <= 0 || elapsed < Integer(L"duration", 3200))
        {
            return false;
        }
        hidden_ = true;
        Publish({L"dismiss"});
        return true;
    }
    phase_ = int(elapsed / 70 % 12);
    return true;
}

bool WSDisplay::Handle(const WSInput& e)
{
    if (!e.Click())
    {
        return false;
    }
    if (tag == L"WSTaskProgress" && e.x >= bounds_.Right() - 64)
    {
        Emit(Flag(L"failed") ? L"retry" : L"cancel");
        return true;
    }
    if (tag == L"WSToast")
    {
        hidden_ = true;
        Emit(L"dismiss");
        return true;
    }
    if (tag == L"WSEmptyState")
    {
        Emit(L"action");
        return true;
    }
    return false;
}

void WSDisplay::Draw(NimCanvas& p)
{
    if (hidden_)
    {
        return;
    }
    auto r = bounds_.Inset(5, 3);
    int x = r.x + r.w / 2, y = r.y + r.h / 2, radius = std::max(1, std::min(r.w, r.h) / 2 - 3);
    double lo = Number(L"min", 0), hi = Number(L"max", 100), value = Number(L"value");
    double f = hi > lo ? std::clamp((value - lo) / (hi - lo), 0., 1.) : 0.;
    auto ink = Flag(L"failed") ? theme.error : theme.accent;
    if (tag == L"WSSpinner")
    {
        for (int i = 0; i < 12; ++i)
        {
            double a = (i + phase_) * .523598776;
            Dot(p, x + int(radius * std::cos(a)), y + int(radius * std::sin(a)), std::max(1, radius / 7),
                Mix(theme.line, ink, i / 11.));
        }
    }
    else if (tag == L"WSToast")
    {
        p.Fill(bounds_, theme.panel);
        p.Fill({bounds_.x, bounds_.y, 4, bounds_.h}, ink);
        Label(p, {r.x + 8, r.y, r.w - 38, r.h}, text);
        Button(p, {r.Right() - 28, r.y, 28, r.h}, L"×");
    }
    else if (tag == L"WSEmptyState")
    {
        Label(p, {r.x, r.y, r.w, r.h / 2}, L"◇", theme.muted, 1);
        Label(p, {r.x, y, r.w, r.h / 2}, text.empty() ? L"暂无数据" : text, theme.muted, 1);
    }
    else if (tag == L"WSTaskProgress")
    {
        Label(p, {r.x, r.y, r.w - 64, r.h - 8}, text + L"   " + Format(f * 100, 0) + L"%");
        Button(p, {r.Right() - 60, r.y, 60, r.h - 8}, Flag(L"failed") ? L"重试" : L"取消");
        Rule(p, {r.x, r.Bottom() - 5, r.w, 4}, f, ink);
    }
    else if (tag == L"WSStatistic")
    {
        Label(p, {r.x, r.y, r.w, r.h / 3}, text, theme.muted);
        p.Text({r.x, r.y + r.h / 3, r.w, 2 * r.h / 3}, Format(value, Integer(L"precision")) + Get(L"unit"), ink,
               std::clamp(r.h / 3, 12, 32), 0, true);
    }
    else if (tag == L"WSSparkline")
    {
        if (values_.empty())
        {
            return;
        }
        auto range = std::minmax_element(values_.begin(), values_.end());
        int px = r.x, py = y;
        for (int i = 0; i < int(values_.size()); ++i)
        {
            int tx = r.x + i * (r.w - 1) / std::max(1, int(values_.size()) - 1);
            int ty =
                r.Bottom() - 1 -
                int((values_[i] - *range.first) / std::max(1e-12, *range.second - *range.first) * (r.h - 2));
            if (i)
            {
                p.Line(px, py, tx, ty, ink, 2);
            }
            px = tx;
            py = ty;
        }
        Dot(p, px, py, 3, ink);
    }
    else
    {
        bool gauge = tag == L"WSGauge";
        double a = gauge ? 2.35619449 : -1.57079633, arc = gauge ? 4.71238898 : 6.28318531;
        p.Arc(x, y, radius, a, arc, theme.line);
        if (f > 0)
        {
            p.Arc(x, y, radius, a, arc * f, ink);
        }
        Dot(p, x, y, std::max(1, radius - std::max(3, radius / 6)), theme.surface);
        Label(p, r, gauge ? Format(value, 1) + Get(L"unit") : Format(100 * f, 0) + L"%", theme.ink, 1, true);
    }
}
