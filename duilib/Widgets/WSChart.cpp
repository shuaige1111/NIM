#include "WSChartStorage.h"
#include <limits>

WSChart::WSChart() : WSWidget(L"WSChart"), data_(std::make_unique<Storage>())
{
}

WSChart::~WSChart() = default;

bool WSChart::UpdateProperty(const std::wstring& key, const std::wstring&)
{
    if (key != L"linewidth")
    {
        return false;
    }
    lineWidth_ = std::clamp(Integer(key, 2), 1, 64);
    return true;
}

void WSChart::Load()
{
    auto names = Split(Get(L"names"));
    const auto types = Split(Get(L"types"));
    const auto axes = Split(Get(L"axes"));
    const auto colors = Split(Get(L"colors"));
    std::vector<WSSeries> data;
    for (auto& values : Split(Get(L"data"), L';'))
    {
        WSSeries s;
        if (data.size() < colors.size())
        {
            s.color = Color(colors[data.size()], 0);
        }
        if (data.size() < types.size())
        {
            s.type = types[data.size()];
        }
        s.rightAxis = data.size() < axes.size() && axes[data.size()] == L"right";
        s.name = data.size() < names.size() ? names[data.size()] : std::to_wstring(data.size() + 1);
        for (auto& value : Split(values, L','))
        {
            auto a = Split(value, L':');
            if (a.empty())
            {
                continue;
            }
            s.points.push_back({a.size() > 1 ? Parse(a[0], 0) : double(s.points.size()),
                                Parse(a.size() > 1 ? a[1] : a[0], 0), a.size() > 2 ? Parse(a[2], 0) : 0});
        }
        data.push_back(std::move(s));
    }
    Data(std::move(data));
}

void WSChart::Data(std::vector<WSSeries> data)
{
    lineWidth_ = std::clamp(Integer(L"linewidth", 2), 1, 64);
    data_->lines.clear();
    data_->lines.reserve(data.size());
    const uint32_t colors[] = {theme.accent, 0xffe49736, 0xff6485db, 0xffcf6681, 0xff569459, 0xff9162b4};
    for (size_t i = 0; i < data.size(); ++i)
    {
        auto& s = data[i];
        if (!s.color)
        {
            s.color = colors[i % 6];
        }
        if (s.type.empty())
        {
            s.type = Get(L"type", L"line");
        }
        data_->lines.emplace_back(std::move(s));
    }
    nearest_ = point_ = -1;
    FitAxes();
    Reset();
}

// 两组数值分别计算量程，缩放时共享横轴和屏幕视野。
void WSChart::FitAxes()
{
    struct WSExtent
    {
        double low = std::numeric_limits<double>::infinity();
        double high = -std::numeric_limits<double>::infinity();

        void Add(double value)
        {
            low = std::min(low, value);
            high = std::max(high, value);
        }

        void Pad(double percent)
        {
            if (low > high)
            {
                low = 0;
                high = 1;
            }
            double pad = high > low ? (high - low) * percent : 0.5;
            low -= pad;
            high += pad;
        }
    };

    WSExtent horizontal, left, right;
    Stacks sums;
    bool bars = false;
    for (const auto& line : data_->lines)
    {
        auto& extent = line.rightAxis ? right : left;
        if (!line.x.minimum.empty())
        {
            horizontal.Add(line.x.minimum.front().second);
            horizontal.Add(line.x.maximum.front().second);
            extent.Add(line.y.minimum.front().second);
            extent.Add(line.y.maximum.front().second);
        }
        // 堆叠图需要按跨序列的同一横坐标重新求和，保留精确的正负分组。
        if (line.type == L"stacked")
        {
            for (const auto& point : line.points)
            {
                if (std::isfinite(point.x) && std::isfinite(point.y))
                {
                    auto& sum = sums[{point.x, line.rightAxis, point.y < 0}];
                    sum += point.y;
                    extent.Add(sum);
                }
            }
        }
        if (line.type == L"bar" || line.type == L"area" || line.type == L"stacked")
        {
            extent.Add(0);
        }
        bars |= line.type == L"bar" || line.type == L"box" || line.type == L"stacked";
    }
    dual_ = right.low <= right.high;
    horizontal.Pad(bars ? 0.1 : 0.015);
    left.Pad(0.06);
    right.Pad(0.06);
    rightMin_ = right.low;
    rightMax_ = right.high;
    full_ = {horizontal.low, horizontal.high, left.low, left.high};
}

double WSChart::LeftValue(double y) const
{
    return full_.bottom + (y - rightMin_) * (full_.top - full_.bottom) / (rightMax_ - rightMin_);
}

double WSChart::RightValue(double y) const
{
    return rightMin_ + (y - full_.bottom) * (rightMax_ - rightMin_) / (full_.top - full_.bottom);
}

// 禁用拖动时保留当前坐标范围，按下未移动仍能选中数据点。
void WSChart::SetDragEnabled(bool enabled)
{
    gesture_ = Gesture::Idle;
    Set(L"draggable", enabled ? L"true" : L"false");
}

void WSChart::Reset()
{
    gesture_ = Gesture::Idle;
    nearest_ = point_ = -1;
    SetView(full_);
}

void WSChart::SetView(WSRange view)
{
    if (!(view.left < view.right && view.bottom < view.top) || !std::isfinite(view.right - view.left) ||
        !std::isfinite(view.top - view.bottom))
    {
        return;
    }
    view_ = view;
    InvalidatePaint(bounds_);
}

NimRect WSChart::Plot() const
{
    int header = Flag(L"legend", true) ? theme.row + 4 : 8;
    return {bounds_.x + 58, bounds_.y + header, std::max(1, bounds_.w - (dual_ ? 116 : 78)),
            std::max(1, bounds_.h - header - theme.row)};
}

int WSChart::X(double x) const
{
    auto r = Plot();
    return r.x + int(std::clamp((x - view_.left) / (view_.right - view_.left) * r.w, -1e6, 1e6));
}

int WSChart::Y(double y, bool rightAxis) const
{
    if (rightAxis)
    {
        y = LeftValue(y);
    }
    auto r = Plot();
    return r.Bottom() - int(std::clamp((y - view_.bottom) / (view_.top - view_.bottom) * r.h, -1e6, 1e6));
}

// 按屏幕宽度限制绘制点数，交互事件仍携带原始序列下标。
void WSChart::Series(NimCanvas& p, const Line& line, int index)
{
    auto r = Plot();
    if (DrawSpecial(p, line))
    {
        return;
    }
    if (line.type == L"pie" || line.type == L"donut")
    {
        double total = 0, start = -1.5707963268;
        for (auto a : line.points)
        {
            total += std::max(0., a.y);
        }
        if (total <= 0)
        {
            return;
        }
        int i = 0;
        for (auto a : line.points)
        {
            double sweep = 6.283185307 * std::max(0., a.y) / total;
            p.Arc(r.x + r.w / 2, r.y + r.h / 2, std::min(r.w, r.h) / 2, start, sweep,
                  Mix(line.color, 0xfff3ac51, double(i++) / line.points.size()));
            start += sweep;
        }
        if (line.type == L"donut")
        {
            Dot(p, r.x + r.w / 2, r.y + r.h / 2, std::min(r.w, r.h) * 3 / 10, theme.surface);
            Label(p, r, Format(total, 1), theme.ink, 1, true);
        }
        return;
    }
    int px = 0, py = 0;
    bool previous = false;
    size_t stride = std::max<size_t>(1, line.points.size() / (size_t(r.w) * 4));
    int bar = std::max(1, r.w / std::max(1, int(line.points.size())) * 3 / 4);
    for (size_t i = 0; i < line.points.size(); i += stride)
    {
        auto a = line.points[i];
        if (!std::isfinite(a.x) || !std::isfinite(a.y) || (line.type == L"error" && !std::isfinite(a.value)))
        {
            previous = false;
            continue;
        }
        double base = 0;
        if (line.type == L"stacked")
        {
            auto& sum = stacks_[{a.x, line.rightAxis, a.y < 0}];
            base = sum;
            sum += a.y;
        }
        int x = X(a.x), y = Y(a.y + base, line.rightAxis);
        double dist = std::hypot(x - mouseX_, y - mouseY_);
        if (dist < distance_)
        {
            nearest_ = index;
            point_ = int(i);
            distance_ = dist;
        }
        if (line.type == L"error")
        {
            const int top = Y(a.y + std::abs(a.value), line.rightAxis);
            const int bottom = Y(a.y - std::abs(a.value), line.rightAxis);
            p.Line(x, top, x, bottom, line.color, lineWidth_);
            p.Line(x - 5, top, x + 5, top, line.color, lineWidth_);
            p.Line(x - 5, bottom, x + 5, bottom, line.color, lineWidth_);
            Dot(p, x, y, 4, line.color);
        }
        else if (line.type == L"scatter")
        {
            Dot(p, x, y, 3, line.color);
        }
        else if (line.type == L"heatmap")
        {
            int w = std::clamp(Integer(L"cell", 10), 1, 512);
            p.Fill({x - w / 2, y - w / 2, w, w},
                   Mix(theme.tint, line.color, std::isfinite(a.value) ? a.value : 0));
        }
        else if (line.type == L"bar" || line.type == L"stacked")
        {
            int zero = Y(base, line.rightAxis);
            p.Fill({x - bar / 2, std::min(y, zero), bar, std::abs(y - zero)}, line.color);
        }
        else if (previous)
        {
            if (line.type == L"area")
            {
                int zero = Y(0, line.rightAxis);
                for (int t = std::max(r.x, std::min(px, x)); t < std::min(r.Right(), std::max(px, x)); ++t)
                {
                    int edge = py + int(double(y - py) * (t - px) / (x - px));
                    p.Fill({t, std::min(edge, zero), 1, std::abs(edge - zero)},
                           Mix(theme.surface, line.color, .22));
                }
            }
            if (line.type == L"curve")
            {
                DrawCurve(p, px, py, x, y, line.color);
            }
            else
            {
                p.Line(px, py, x, y, line.color, lineWidth_);
            }
        }
        else
        {
            Dot(p, x, y, 2, line.color);
        }
        px = x;
        py = y;
        previous = true;
    }
}

// 平滑段只在相邻点之间插值，避免超出真实数据的局部极值。
void WSChart::DrawCurve(NimCanvas& p, int x1, int y1, int x2, int y2, uint32_t color)
{
    int px = x1, py = y1;
    const int count = std::clamp(std::abs(x2 - x1) / 4, 1, 48);
    for (int i = 1; i <= count; ++i)
    {
        const double t = double(i) / count;
        int x = x1 + int(std::round((x2 - x1) * t));
        int y = y1 + int(std::round((y2 - y1) * t * t * (3 - 2 * t)));
        p.Line(px, py, x, y, color, lineWidth_);
        px = x;
        py = y;
    }
}

void WSChart::DrawAxes(NimCanvas& p, NimRect r)
{
    const auto& shape = data_->lines.front().type;
    bool pie = shape == L"pie" || shape == L"donut" || shape == L"radar" || shape == L"horizontal" ||
               shape == L"polar";
    if (!pie)
    {
        int steps = std::clamp(r.h / 44, 1, 6), columns = std::clamp(r.w / 96, 1, 8);
        for (int i = 0; i <= steps; ++i)
        {
            int y = r.Bottom() - i * r.h / steps;
            p.Fill({r.x, y, r.w, 1}, theme.line);
            double value = view_.bottom + (view_.top - view_.bottom) * i / steps;
            Label(p, {bounds_.x, y - 10, 51, 20}, Format(value), theme.muted, 2);
            if (dual_)
            {
                Label(p, {r.Right() + 5, y - 10, 52, 20}, Format(RightValue(value)), theme.muted);
            }
        }
        for (int i = 0; i <= columns; ++i)
        {
            int x = r.x + i * r.w / columns;
            Label(p, {std::min(x - 35, bounds_.Right() - 72), r.Bottom(), 70, theme.row},
                  Format(view_.left + (view_.right - view_.left) * i / columns, 1), theme.muted, 1);
        }
    }
    if (Flag(L"legend", true))
    {
        int width = std::max(1, (bounds_.w - 40) / int(data_->lines.size()));
        for (int i = 0; i < int(data_->lines.size()); ++i)
        {
            auto& s = data_->lines[i];
            auto c = s.visible ? s.color : theme.muted;
            int x = bounds_.x + i * width;
            Dot(p, x + 10, bounds_.y + theme.row / 2, 4, c);
            Label(p, {x + 20, bounds_.y, width - 22, theme.row}, s.name, c);
        }
        Button(p, {bounds_.Right() - 36, bounds_.y, 36, theme.row}, L"↺");
    }
}

void WSChart::Draw(NimCanvas& p)
{
    if (data_->lines.empty())
    {
        Label(p, bounds_, L"暂无数据", theme.muted, 1);
        return;
    }
    auto r = Plot();
    const auto& shape = data_->lines.front().type;
    bool pie = shape == L"pie" || shape == L"donut" || shape == L"radar" || shape == L"horizontal" ||
               shape == L"polar";
    DrawAxes(p, r);
    p.Save(r);
    if (props_.count(L"bandstart"))
    {
        int x = X(Number(L"bandstart"));
        p.Fill({x, r.y, X(Number(L"bandend")) - x, r.h}, theme.tint);
    }
    nearest_ = -1;
    point_ = -1;
    distance_ = 18;
    stacks_.clear();
    for (int i = 0; i < int(data_->lines.size()); ++i)
    {
        if (data_->lines[i].visible)
        {
            Series(p, data_->lines[i], i);
        }
    }
    if (props_.count(L"threshold"))
    {
        p.Fill({r.x, Y(Number(L"threshold")), r.w, 1}, theme.error);
    }
    if (gesture_ == Gesture::BoxZoom && DragEnabled())
    {
        NimRect box{std::min(sx_, mouseX_), std::min(sy_, mouseY_), std::abs(sx_ - mouseX_),
                    std::abs(sy_ - mouseY_)};
        p.Fill(box, (theme.accent & 0xffffff) | 0x30000000);
        p.Stroke(box, theme.accent);
    }
    else if (!pie && r.Has(mouseX_, mouseY_) && hot_)
    {
        p.Fill({mouseX_, r.y, 1, r.h}, theme.muted);
        p.Fill({r.x, mouseY_, r.w, 1}, theme.muted);
        if (nearest_ >= 0)
        {
            auto& s = data_->lines[nearest_];
            auto a = s.points[point_];
            Dot(p, X(a.x), Y(a.y, s.rightAxis), 5, s.color);
            NimRect tip{std::max(r.x, std::min(mouseX_ + 10, r.Right() - 185)),
                        std::max(r.y, mouseY_ - theme.row - 8), 185, theme.row};
            p.Fill(tip, theme.panel);
            p.Stroke(tip, theme.line);
            Label(p, tip.Inset(4, 0), s.name + L"   " + Format(a.x) + L" / " + Format(a.y));
        }
    }
    p.Restore();
}

bool WSChart::Handle(const WSInput& e)
{
    auto r = Plot();
    if (e.type == WSType::Cancel || e.type == WSType::Blur)
    {
        gesture_ = Gesture::Idle;
        return true;
    }
    if (e.Click() && e.y < r.y && Flag(L"legend", true))
    {
        if (e.x >= bounds_.Right() - 36)
        {
            Reset();
        }
        else if (!data_->lines.empty())
        {
            int n = (e.x - bounds_.x) / std::max(1, (bounds_.w - 40) / int(data_->lines.size()));
            if (n >= 0 && n < int(data_->lines.size()))
            {
                data_->lines[n].visible = !data_->lines[n].visible;
                Emit(L"legend", n);
            }
            return true;
        }
    }
    else if (e.type == WSType::Double)
    {
        Reset();
    }
    else if (e.type == WSType::Press && r.Has(e.x, e.y))
    {
        gesture_ = !DragEnabled() ? Gesture::Click : e.shift ? Gesture::BoxZoom : Gesture::Pan;
        sx_ = e.x;
        sy_ = e.y;
        start_ = view_;
        moved_ = false;
        return true;
    }
    else if (e.type == WSType::Wheel && Flag(L"zoom", true) && r.Has(e.x, e.y))
    {
        Zoom(e, r);
    }
    else if (gesture_ != Gesture::Idle && (e.type == WSType::Move || e.type == WSType::Release))
    {
        const auto before = view_;
        PanOrSelect(e, r);
        if (before.left == view_.left && before.right == view_.right && before.bottom == view_.bottom &&
            before.top == view_.top)
        {
            return true;
        }
    }
    else
    {
        return false;
    }
    if (viewChanged)
    {
        viewChanged(view_);
    }
    return true;
}

// 光标下的数据点在缩放前后保持同一屏幕位置。
void WSChart::Zoom(const WSInput& e, NimRect r)
{
    double factor = e.delta > 0 ? 1.25 : .8;
    double dx = (view_.right - view_.left) * (1 - factor), dy = (view_.top - view_.bottom) * (1 - factor);
    double x = double(e.x - r.x) / r.w, y = double(r.Bottom() - e.y) / r.h;
    SetView({view_.left + x * dx, view_.right - (1 - x) * dx, view_.bottom + y * dy, view_.top - (1 - y) * dy});
}

// 每次拖动都从按下时的视野换算，避免逐帧累计误差。
void WSChart::PanOrSelect(const WSInput& e, NimRect r)
{
    double dx = (start_.right - start_.left) / r.w, dy = (start_.top - start_.bottom) / r.h;
    moved_ |= std::abs(sx_ - e.x) + std::abs(sy_ - e.y) > 3;
    if (!DragEnabled())
    {
        gesture_ = Gesture::Click;
    }
    if (gesture_ == Gesture::Pan && moved_)
    {
        double x = (sx_ - e.x) * dx, y = (e.y - sy_) * dy;
        SetView({start_.left + x, start_.right + x, start_.bottom + y, start_.top + y});
    }
    if (e.type == WSType::Release)
    {
        if (gesture_ == Gesture::BoxZoom && moved_)
        {
            SetView({start_.left + (std::min(sx_, e.x) - r.x) * dx,
                     start_.left + (std::max(sx_, e.x) - r.x) * dx,
                     start_.bottom + (r.Bottom() - std::max(sy_, e.y)) * dy,
                     start_.bottom + (r.Bottom() - std::min(sy_, e.y)) * dy});
        }
        if (!moved_ && nearest_ >= 0)
        {
            Emit(L"point", point_, data_->lines[nearest_].name, nearest_);
        }
        gesture_ = Gesture::Idle;
    }
}
