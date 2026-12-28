#include "WSTable.h"

// 展开箭头和勾选框跟随层级缩进，锁定按钮始终靠右。绘制和命中共用这些区域。
WSTable::WSLayerParts WSTable::LayerParts(int id, NimRect cell) const
{
    const int depth = Depth(id);
    const int left = cell.x + 2 + std::min(depth, cell.w / 14) * 14;
    const int right = cell.Right();
    WSLayerParts parts;
    if (Depth(id + 1) > depth)
    {
        parts.arrow = {left, cell.y, 20, cell.h};
    }
    parts.check = {left + 20, cell.y, 24, cell.h};
    parts.lock = {right - 26, cell.y, 26, cell.h};
    const int label = parts.check.Right();
    parts.label = {label, cell.y, std::max(0, parts.lock.x - label), cell.h};
    return parts;
}

void WSTable::DrawLayer(NimCanvas& p, int id, const WSLayerParts& parts) const
{
    const int y = parts.check.y + parts.check.h / 2;
    if (parts.arrow.w)
    {
        const int x = parts.arrow.x + parts.arrow.w / 2;
        const auto color = parts.arrow.Has(mouseX_, mouseY_) ? theme.accent : theme.muted;
        if (folded_.count(id))
        {
            p.Line(x - 2, y - 4, x + 2, y, color, 2);
            p.Line(x + 2, y, x - 2, y + 4, color, 2);
        }
        else
        {
            p.Line(x - 4, y - 2, x, y + 2, color, 2);
            p.Line(x, y + 2, x + 4, y - 2, color, 2);
        }
        Dot(p, x + (folded_.count(id) ? 2 : 0), y + (folded_.count(id) ? 0 : 2), 1, color);
    }
    // 图层树保留原来的 hidden 事件语义，只有可见行才画勾。
    CheckBox(p, parts.check, !checked_.count(id), parts.check.Has(mouseX_, mouseY_));
    if (parts.lock.x < parts.check.Right())
    {
        return;
    }
    const bool locked = locked_.count(id) != 0;
    const bool hot = parts.lock.Has(mouseX_, mouseY_);
    const int x = parts.lock.x + parts.lock.w / 2;
    const auto ink = hot ? theme.accent : locked ? theme.ink : Mix(theme.line, theme.muted, .55);
    const int shackle = locked ? x : x + 2;
    p.Line(shackle - 4, y - 1, shackle - 4, y - 5, ink, 2);
    p.Line(shackle - 4, y - 5, shackle - 2, y - 7, ink, 2);
    p.Line(shackle - 2, y - 7, shackle + 2, y - 7, ink, 2);
    p.Line(shackle + 2, y - 7, shackle + 4, y - 5, ink, 2);
    p.Line(shackle + 4, y - 5, shackle + 4, locked ? y : y - 4, ink, 2);
    if (locked)
    {
        p.Fill({x - 6, y - 1, 12, 8}, ink);
        p.Fill({x - 1, y + 1, 2, 4}, theme.surface);
    }
    else
    {
        p.Stroke({x - 6, y - 1, 12, 8}, ink);
    }
}

bool WSTable::ToggleLayer(int id, NimRect cell, const WSInput& event)
{
    const auto parts = LayerParts(id, cell);
    auto toggle = [this, id](std::set<int>& states, const wchar_t* action)
    {
        const bool on = states.erase(id) == 0;
        if (on)
        {
            states.insert(id);
        }
        Emit(action, id, on ? L"1" : L"0");
    };
    if (parts.arrow.Has(event.x, event.y))
    {
        toggle(folded_, L"fold");
        Rebuild();
    }
    else if (parts.check.Has(event.x, event.y))
    {
        toggle(checked_, L"hidden");
    }
    else if (parts.lock.x >= parts.check.Right() && parts.lock.Has(event.x, event.y))
    {
        toggle(locked_, L"lock");
    }
    else
    {
        return false;
    }
    return true;
}
