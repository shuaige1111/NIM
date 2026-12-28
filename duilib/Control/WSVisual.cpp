#include "duilib/UIlib.h"
#include "core/NimLog.h"
#include <cwchar>
#include <cmath>
#include <algorithm>

void WSVisual::Chart(ChartType kind, Series points)
{
    kind_ = kind;
    content_ = std::move(points);
    Invalidate();
}

void WSVisual::QR(const std::wstring& address)
{
    auto& matrix = content_.emplace<WSVisualData::QrCode>();
    if (!address.empty() && !matrix.Encode(NimUi::Utf8(address)))
    {
        NimLog::Warn("ui.qr.encode_failed");
    }
    Invalidate();
}

// 图例和柱形根据可用区域分配，剩余项目合并到“其他”。
void WSVisual::Paint(ui::IRenderContext* dc, const ui::UiRect&)
{
    const auto r = GetPos();
    int w = r.GetWidth(), h = r.GetHeight(), line = NimUi::Scale(23);
    if (const auto* matrix = std::get_if<WSVisualData::QrCode>(&content_))
    {
        const int n = matrix->Size(), unit = (std::min)(w, h) / (n + 8);
        if (n == 0 || unit < 1)
        {
            return;
        }
        int x0 = r.left + (w - n * unit) / 2, y0 = r.top + (h - n * unit) / 2;
        dc->DrawColor({x0 - 4 * unit, y0 - 4 * unit, x0 + (n + 4) * unit, y0 + (n + 4) * unit}, 0xffffffff);
        for (int y = 0; y < n; ++y)
        {
            for (int x = 0; x < n; ++x)
            {
                if (matrix->IsDark(x, y))
                {
                    dc->DrawColor({x0 + x * unit, y0 + y * unit, x0 + (x + 1) * unit, y0 + (y + 1) * unit},
                                  0xff0b1926);
                }
            }
        }
        return;
    }
    if (h < 3 * line || w < 3 * line)
    {
        return;
    }
    int limit = (std::max)(1, kind_ == ChartType::Pie ? h / line : w / (line * 4));
    const auto chart = WSVisualData::Fit(std::get<Series>(content_), limit, L"其他");
    const auto& data = chart.points;
    const UINT flags = DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS;
    if (!(chart.total > 0))
    {
        dc->DrawText(r, L"暂无可绘制的数据", 0xff9fb3ca, L"body", flags);
        return;
    }
    DWORD colors[] = {0xff55d7c6, 0xff82b0ff, 0xfffab77c, 0xffaf9aff, 0xffff82a7, 0xff74d295};
    int step = w / int(data.size()), base = r.bottom - line - 4, side = (std::min)(h - 12, w / 2 - 12);
    float angle = -90.f;
    int lastX = 0, lastY = 0;
    for (int i = 0; i < int(data.size()); ++i)
    {
        auto color = colors[i % 6];
        double value = data[i].second;
        wchar_t label[80]{};
        if (kind_ == ChartType::Pie)
        {
            float sweep = float(std::abs(value) / chart.total * 360);
            {
                auto path = ui::GlobalManager::CreatePath();
                auto brush = ui::GlobalManager::CreateBrush(color);
                path->AddPie(r.left + 6, r.top + 6, side, side, angle, sweep);
                dc->FillPath(path.get(), brush.get());
            }
            angle += sweep;
            std::swprintf(label, std::size(label), L"  %.1f%%", sweep / 3.6);
            dc->DrawText({r.left + side + line, r.top + i * line, r.right, r.top + (i + 1) * line},
                         data[i].first + label, color, L"body", flags & ~DT_CENTER);
        }
        else
        {
            int left = r.left + i * step, x = left + step / 2,
                y = base - int(std::abs(value) / chart.peak * (h - line * 2 - 10));
            if (kind_ == ChartType::Bar)
            {
                dc->DrawColor({left + step / 4, y, left + step * 3 / 4, base}, color);
            }
            else
            {
                if (i)
                {
                    dc->DrawLine({lastX, lastY, x, y}, 2, colors[0]);
                }
                dc->FillEllipse({x - 4, y - 4, x + 4, y + 4}, color);
                lastX = x;
                lastY = y;
            }
            std::swprintf(label, std::size(label), L"%.2f", value);
            dc->DrawText({left, y - line - 3, left + step, y - 3}, label, color, L"small", flags);
            dc->DrawText({left, base, left + step, r.bottom}, data[i].first, 0xffd0deea, L"small", flags);
        }
    }
}
