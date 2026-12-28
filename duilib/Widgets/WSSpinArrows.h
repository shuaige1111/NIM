#pragma once
#include "WSWidget.h"

// 输入框和表格编辑器共用箭头的绘制、命中范围和禁用状态。
class WSSpinArrows final
{
  public:
    static int Width(NimRect r)
    {
        if (r.w < 24 || r.h < 12)
        {
            return 0;
        }
        return std::min(std::clamp(r.h * 3 / 4, 20, 28), r.w / 3);
    }

    static int Hit(NimRect r, int x, int y)
    {
        if (!r.Has(x, y) || x < r.Right() - Width(r))
        {
            return 0;
        }
        return y < r.y + r.h / 2 ? 1 : -1;
    }

    static void Paint(NimCanvas& p, NimRect r, const WSTheme& theme, int hover, int pressed, bool canIncrease,
                      bool canDecrease)
    {
        int width = Width(r);
        if (width < 8 || r.h < 12)
        {
            return;
        }
        int left = r.Right() - width, mid = r.y + r.h / 2;
        p.Fill({left, r.y, width, r.h}, theme.panel);
        for (int direction : {1, -1})
        {
            bool available = direction > 0 ? canIncrease : canDecrease;
            NimRect half{left, direction > 0 ? r.y : mid, width, direction > 0 ? mid - r.y : r.Bottom() - mid};
            auto ink = available ? theme.muted : theme.line;
            if (available && (pressed == direction || hover == direction))
            {
                p.Fill(half, pressed == direction ? theme.accent : theme.tint);
                ink = pressed == direction ? theme.surface : theme.accent;
            }
            int x = left + (width + 1) / 2;
            int y = half.y + half.h / 2;
            int size = std::clamp(half.h / 4, 2, 4);
            p.Line(x - size, y + direction, x, y - direction * 2, ink, 2);
            p.Line(x, y - direction * 2, x + size, y + direction, ink, 2);
        }
        p.Fill({left, r.y, 1, r.h}, theme.line);
        p.Fill({left + 1, mid, width - 1, 1}, theme.line);
    }
};
