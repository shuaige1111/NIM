#pragma once
#include "WSChart.h"
#include <deque>

// 记录仍在窗口内的极值候选。旧点过期时只弹出队首，不重新扫描其他数据。
class WSChartExtent final
{
  public:
    using Element = std::pair<uint64_t, double>;
    std::deque<Element> minimum, maximum;
    void Add(uint64_t id, double low, double high)
    {
        while (!minimum.empty() && minimum.back().second >= low)
        {
            minimum.pop_back();
        }
        while (!maximum.empty() && maximum.back().second <= high)
        {
            maximum.pop_back();
        }
        minimum.emplace_back(id, low);
        maximum.emplace_back(id, high);
    }
    void Trim(uint64_t first)
    {
        while (!minimum.empty() && minimum.front().first < first)
        {
            minimum.pop_front();
        }
        while (!maximum.empty() && maximum.front().first < first)
        {
            maximum.pop_front();
        }
    }
};

struct WSChart::Line
{
    std::wstring name;
    std::deque<WSPoint> points;
    uint32_t color = 0;
    std::wstring type;
    bool visible = true, rightAxis = false;
    WSChartExtent x, y;
    uint64_t next = 0;

    explicit Line(WSSeries&& source)
        : name(std::move(source.name)), color(source.color), type(std::move(source.type)),
          visible(source.visible), rightAxis(source.rightAxis)
    {
        for (const auto& point : source.points)
        {
            Push(point);
        }
    }

    void Push(WSPoint point)
    {
        points.push_back(point);
        auto id = next++;
        if (std::isfinite(point.x) && std::isfinite(point.y))
        {
            x.Add(id, point.x, point.x);
            auto error = type == L"error" && std::isfinite(point.value) ? std::abs(point.value) : 0.;
            y.Add(id, point.y - error, point.y + error);
        }
    }
    void Trim(size_t limit)
    {
        while (points.size() > limit)
        {
            points.pop_front();
        }
        x.Trim(next - points.size());
        y.Trim(next - points.size());
    }
};

class WSChart::Storage final
{
  public:
    std::vector<Line> lines;
};
