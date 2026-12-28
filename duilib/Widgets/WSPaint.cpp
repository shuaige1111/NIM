#include "WSPaint.h"

WSTransform WSTransform::Rotation(double angle, double x, double y)
{
    double s = std::sin(angle), c = std::cos(angle);
    return {c, s, -s, c, x - c * x + s * y, y - s * x - c * y};
}

WSTransform WSTransform::Then(const WSTransform& n) const
{
    return {n.a * a + n.c * b, n.b * a + n.d * b,          n.a * c + n.c * d,
            n.b * c + n.d * d, n.a * tx + n.c * ty + n.tx, n.b * tx + n.d * ty + n.ty};
}

WSPath& WSPath::Move(double x, double y)
{
    first_ = points_.size();
    points_.push_back({x, y, true});
    return *this;
}

WSPath& WSPath::Line(double x, double y)
{
    if (points_.empty())
    {
        return Move(x, y);
    }
    points_.push_back({x, y, false});
    return *this;
}

WSPath& WSPath::Close()
{
    if (!points_.empty())
    {
        Line(points_[first_].x, points_[first_].y);
    }
    return *this;
}

WSPath& WSPath::Cubic(double ax, double ay, double bx, double by, double x, double y)
{
    if (points_.empty())
    {
        return Move(x, y);
    }
    const auto start = points_.back();
    int steps = int(std::clamp(
        (std::hypot(ax - start.x, ay - start.y) + std::hypot(bx - ax, by - ay) + std::hypot(x - bx, y - by)) /
            3.,
        6., 128.));
    for (int i = 1; i <= steps; ++i)
    {
        const double t = double(i) / steps, u = 1 - t;
        Line(u * u * u * start.x + 3 * u * u * t * ax + 3 * u * t * t * bx + t * t * t * x,
             u * u * u * start.y + 3 * u * u * t * ay + 3 * u * t * t * by + t * t * t * y);
    }
    return *this;
}

std::vector<WSPath::Vertex> WSPath::Map(WSTransform t) const
{
    auto result = points_;
    for (auto& p : result)
    {
        auto x = p.x;
        p.x = t.a * x + t.c * p.y + t.tx;
        p.y = t.b * x + t.d * p.y + t.ty;
    }
    return result;
}

void WSPath::Draw(NimCanvas& p, uint32_t color, int width, WSTransform transform) const
{
    const auto points = Map(transform);
    for (size_t i = 1; i < points.size(); ++i)
    {
        auto a = points[i - 1], b = points[i];
        if (!b.start)
        {
            p.Line(int(std::round(a.x)), int(std::round(a.y)), int(std::round(b.x)), int(std::round(b.y)),
                   color, width);
        }
    }
}

// 奇偶规则填充闭合路径，多个轮廓共享一组扫描线。
void WSPath::Fill(NimCanvas& p, uint32_t color, WSTransform t) const
{
    auto points = Map(t);
    if (points.size() < 3)
    {
        return;
    }
    double top = points[0].y, bottom = top;
    for (auto v : points)
    {
        top = std::min(top, v.y);
        bottom = std::max(bottom, v.y);
    }
    if (bottom - top > 65536)
    {
        return;
    }
    std::vector<double> hits;
    for (int y = int(std::floor(top)); y < bottom; ++y)
    {
        hits.clear();
        for (size_t i = 1; i < points.size(); ++i)
        {
            auto a = points[i - 1], b = points[i];
            if (b.start || (a.y > y + .5) == (b.y > y + .5))
            {
                continue;
            }
            hits.push_back(a.x + (y + .5 - a.y) * (b.x - a.x) / (b.y - a.y));
        }
        std::sort(hits.begin(), hits.end());
        for (size_t i = 1; i < hits.size(); i += 2)
        {
            int left = int(std::round(hits[i - 1]));
            p.Fill({left, y, int(std::round(hits[i])) - left, 1}, color);
        }
    }
}

uint32_t WSPainter::Blend(uint32_t from, uint32_t to, double t)
{
    uint32_t c = 0;
    t = std::clamp(t, 0., 1.);
    for (int i = 0; i < 32; i += 8)
    {
        c |= uint32_t(((from >> i) & 255) * (1 - t) + ((to >> i) & 255) * t + .5) << i;
    }
    return c;
}

void WSPainter::RoundRect(NimCanvas& p, NimRect r, int radius, uint32_t c)
{
    if (r.w <= 0 || r.h <= 0)
    {
        return;
    }
    int d = std::clamp(radius, 0, std::min(r.w, r.h) / 2);
    p.Fill({r.x, r.y + d, r.w, r.h - 2 * d}, c);
    for (int i = 0; i < d; ++i)
    {
        const double h = d - i - .5;
        const int dx = int(std::round(d - std::sqrt(d * d - h * h)));
        p.Fill({r.x + dx, r.y + i, r.w - 2 * dx, 1}, c);
        p.Fill({r.x + dx, r.Bottom() - 1 - i, r.w - 2 * dx, 1}, c);
    }
}

void WSPainter::Gradient(NimCanvas& p, NimRect r, uint32_t a, uint32_t b, bool vertical)
{
    const int n = vertical ? r.h : r.w;
    for (int i = 0; i < n; ++i)
    {
        p.Fill(vertical ? NimRect{r.x, r.y + i, r.w, 1} : NimRect{r.x + i, r.y, 1, r.h},
               Blend(a, b, double(i) / std::max(1, n - 1)));
    }
}

void WSPainter::Radial(NimCanvas& p, NimRect r, uint32_t inner, uint32_t outer)
{
    if (r.w <= 0 || r.h <= 0)
    {
        return;
    }
    const int w = std::min(512, r.w), h = std::min(512, r.h);
    std::vector<uint32_t> pixels(size_t(w) * h);
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            const auto v = Blend(inner, outer, std::hypot((x + .5) * 2 / w - 1, (y + .5) * 2 / h - 1));
            const auto alpha = v >> 24;
            pixels[size_t(y) * w + x] = (alpha << 24) | (((v & 0xff) * alpha / 255)) |
                                        ((((v >> 8) & 0xff) * alpha / 255) << 8) |
                                        ((((v >> 16) & 0xff) * alpha / 255) << 16);
        }
    }
    p.Pixels(r, pixels.data(), w, h);
}

void WSPainter::Shadow(NimCanvas& p, NimRect r, int radius, int blur, uint32_t color)
{
    int n = std::clamp(blur, 1, 36);
    for (int i = n; i >= 1; --i)
    {
        uint32_t a = uint32_t(std::round(double(color >> 24) * (n + 1 - i) * 2 / (n * (n + 1))));
        RoundRect(p, r.Inset(-i, -i), radius + i, (color & 0xffffff) | (a << 24));
    }
}

// 水平和垂直各做一次滑动平均，边缘重复最外侧像素。
void WSPainter::Blur(std::vector<uint32_t>& pixels, int w, int h, int radius)
{
    if (w <= 0 || h <= 0 || radius <= 0 || pixels.size() != size_t(w) * h)
    {
        return;
    }
    int d = std::min(radius, 128);
    std::vector<uint32_t> out(pixels.size());
    for (int pass = 0; pass < 2; ++pass)
    {
        const int cols = pass ? h : w, rows = pass ? w : h;
        for (int i = 0; i < rows; ++i)
        {
            auto at = [&](int j)
            {
                j = std::clamp(j, 0, cols - 1);
                return pass ? size_t(j) * w + i : size_t(i) * w + j;
            };
            std::array<int, 4> sums{};
            auto add = [&](int j, int sign)
            {
                uint32_t v = pixels[at(j)];
                for (int k = 0; k < 4; ++k)
                {
                    sums[k] += sign * int((v >> (k * 8)) & 255);
                }
            };
            for (int j = -d; j <= d; ++j)
            {
                add(j, 1);
            }
            for (int j = 0; j < cols; ++j)
            {
                uint32_t value = 0;
                for (int k = 0; k < 4; ++k)
                {
                    value |= uint32_t(sums[k] / (2 * d + 1)) << (8 * k);
                }
                out[at(j)] = value;
                add(j - d, -1);
                add(j + d + 1, 1);
            }
        }
        pixels.swap(out);
    }
}
