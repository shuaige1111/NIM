#include "WSChartStorage.h"
#include "WSPaint.h"

void WSChart::Append(size_t series, WSPoint point, size_t maximum, bool follow)
{
    if (series >= data_->lines.size() || !maximum || !std::isfinite(point.x) || !std::isfinite(point.y))
    {
        return;
    }
    data_->lines[series].Push(point);
    FinishAppend(series, maximum, follow);
}

// 一批采样只更新一次坐标轴和重绘区域。
void WSChart::AppendBatch(size_t series, const std::vector<WSPoint>& points, size_t maximum, bool follow)
{
    if (series >= data_->lines.size() || !maximum)
    {
        return;
    }
    auto& line = data_->lines[series];
    auto before = line.next;
    for (const auto& point : points)
    {
        if (std::isfinite(point.x) && std::isfinite(point.y))
        {
            line.Push(point);
            line.Trim(maximum);
        }
    }
    if (line.next != before)
    {
        FinishAppend(series, maximum, follow);
    }
}

void WSChart::FinishAppend(size_t series, size_t maximum, bool follow)
{
    data_->lines[series].Trim(maximum);
    nearest_ = point_ = -1;
    FitAxes();
    if (follow)
    {
        view_ = full_;
    }
    InvalidatePaint(bounds_);
}

WSSeries WSChart::Histogram(const std::vector<double>& values, int bins)
{
    WSSeries series;
    series.name = L"频数";
    series.type = L"bar";
    std::vector<double> sample;
    for (double v : values)
    {
        if (std::isfinite(v))
        {
            sample.push_back(v);
        }
    }
    if (sample.empty())
    {
        return series;
    }
    auto minmax = std::minmax_element(sample.begin(), sample.end());
    double lo = *minmax.first, hi = *minmax.second;
    if (lo == hi)
    {
        series.points.push_back({lo, double(sample.size())});
        return series;
    }
    bins = std::clamp(bins, 1, 4096);
    double step = (hi - lo) / bins;
    if (!std::isfinite(step) || step <= 0)
    {
        return series;
    }
    for (int i = 0; i < bins; ++i)
    {
        series.points.push_back({lo + (i + .5) * step, 0});
    }
    for (auto v : sample)
    {
        int index = std::clamp(int((v - lo) / step), 0, bins - 1);
        ++series.points[index].y;
    }
    return series;
}

// 雷达图和水平条形图使用独立坐标系，保留通用图例及 SVG 导出。
bool WSChart::DrawSpecial(NimCanvas& p, const Line& line)
{
    if (line.type == L"box")
    {
        DrawBoxes(p, line);
        return true;
    }
    if (line.type != L"radar" && line.type != L"horizontal" && line.type != L"polar")
    {
        return false;
    }
    auto r = Plot().Inset(6, 6);
    auto count = int(line.points.size());
    if (count < 1 || r.w < 10 || r.h < 10)
    {
        return true;
    }
    double maximum = 1e-12;
    for (auto value : line.points)
    {
        if (std::isfinite(value.y))
        {
            maximum = std::max(maximum, std::abs(value.y));
        }
    }
    if (line.type == L"polar")
    {
        DrawPolar(p, line, maximum);
        return true;
    }
    if (line.type == L"horizontal")
    {
        int step = std::max(1, r.h / count);
        const bool negative = std::any_of(line.points.begin(), line.points.end(),
                                          [](const WSPoint& a)
                                          {
                                              return a.y < 0;
                                          });
        int width = (r.w - 60) / (negative ? 2 : 1);
        int origin = r.x + (negative ? width : 0);
        for (int i = 0; i < count && i * step < r.h; ++i)
        {
            double value = line.points[i].y;
            if (!std::isfinite(value))
            {
                continue;
            }
            int w = int(width * value / maximum), y = r.y + i * step;
            WSPainter::RoundRect(
                p, {origin + std::min(0, w), y + step / 5, std::abs(w), std::max(1, step * 3 / 5)}, 4,
                line.color);
            Label(p, {r.Right() - 56, y, 56, step}, Format(value, 1), theme.ink, 2);
        }
        return true;
    }
    double radius = std::min(r.w, r.h) * .43;
    int x = r.x + r.w / 2, y = r.y + r.h / 2;
    for (int level = 1; level <= 6; ++level)
    {
        WSPath outline;
        for (int i = 0; i < count; ++i)
        {
            double angle = i * 6.283185307 / count - 1.570796327;
            double value = line.points[i].y;
            double dist = radius * (level < 6              ? level * .2
                                    : std::isfinite(value) ? std::abs(value) / maximum
                                                           : 0.);
            double px = x + std::cos(angle) * dist, py = y + std::sin(angle) * dist;
            outline.Line(px, py);
            if (level == 5)
            {
                p.Line(x, y, int(px), int(py), theme.line);
            }
            if (level == 6)
            {
                Dot(p, int(px), int(py), 3, line.color);
            }
        }
        outline.Close();
        if (level == 6)
        {
            outline.Fill(p, Mix(theme.surface, line.color, .22));
        }
        outline.Draw(p, level == 6 ? line.color : theme.line, level == 6 ? lineWidth_ : 1);
    }
    return true;
}

// 同一横坐标的原始样本组成一组，箱体取四分位区间，须线取样本最小值和最大值。
void WSChart::DrawBoxes(NimCanvas& p, const Line& line)
{
    std::map<double, std::vector<double>> samples;
    for (auto point : line.points)
    {
        if (std::isfinite(point.x) && std::isfinite(point.y))
        {
            samples[point.x].push_back(point.y);
        }
    }
    int width = std::clamp(Plot().w / std::max(1, int(samples.size())) / 4, 2, 40);
    for (auto& group : samples)
    {
        auto& data = group.second;
        std::sort(data.begin(), data.end());
        auto position = [&](double fraction)
        {
            double pos = fraction * (data.size() - 1);
            auto i = size_t(pos);
            double diff = data[std::min(i + 1, data.size() - 1)] - data[i];
            return Y(data[i] + (pos - i) * diff, line.rightAxis);
        };
        int x = X(group.first);
        int top = position(1), bottom = position(0), mid = position(.5);
        int q3 = position(.75), q1 = position(.25);
        p.Line(x, top, x, bottom, line.color);
        p.Line(x - width / 2, top, x + width / 2, top, line.color);
        p.Line(x - width / 2, bottom, x + width / 2, bottom, line.color);
        NimRect body{x - width, q3, width * 2, std::max(1, q1 - q3)};
        p.Fill(body, Mix(theme.surface, line.color, .23));
        p.Stroke(body, line.color);
        p.Line(x - width, mid, x + width, mid, line.color, lineWidth_);
    }
}

// 极坐标的横轴为角度，零度朝右，角度沿逆时针方向增大。
void WSChart::DrawPolar(NimCanvas& p, const Line& line, double maximum)
{
    const auto r = Plot();
    const int x = r.x + r.w / 2, y = r.y + r.h / 2;
    const double radius = std::min(r.w, r.h) * .45;
    for (int ring = 1; ring <= 4; ++ring)
    {
        WSPath circle;
        for (int i = 0; i < 96; ++i)
        {
            double angle = i * 6.283185307 / 96;
            circle.Line(x + radius * ring * std::cos(angle) / 4, y - radius * ring * std::sin(angle) / 4);
        }
        circle.Close();
        circle.Draw(p, theme.line, 1);
    }
    p.Line(x - int(radius), y, x + int(radius), y, theme.line);
    p.Line(x, y - int(radius), x, y + int(radius), theme.line);
    WSPath path;
    for (auto point : line.points)
    {
        if (std::isfinite(point.x) && std::isfinite(point.y))
        {
            const double angle = std::fmod(point.x, 360.) * 3.141592654 / 180;
            const double d = point.y / maximum * radius;
            path.Line(x + std::cos(angle) * d, y - std::sin(angle) * d);
        }
    }
    path.Draw(p, line.color, lineWidth_);
}
