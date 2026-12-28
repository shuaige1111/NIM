#include "WSComponents.h"

void WSPanelBase::Load()
{
    expanded_ = Flag(L"expanded", tag != L"WSDrawer");
    phase_ = 0;
}

bool WSPanelBase::Expanded() const
{
    return expanded_;
}

void WSPanelBase::Arrange(NimRect area, size_t count)
{
    WSWidget::Arrange(area, count);
    slots_.assign(count, {});
    if (!count || !expanded_)
    {
        return;
    }
    if (tag == L"WSDrawer")
    {
        int width = std::clamp(Integer(L"panelwidth", 280), 0, std::max(0, area.w));
        if (Get(L"side", L"right") == L"right")
        {
            area.x = area.Right() - width;
        }
        area.w = width;
    }
    area = area.Inset(theme.gap, theme.gap);
    if (tag == L"WSFormItem")
    {
        int label = Integer(L"labelwidth", 110);
        area.x += label;
        area.w -= label;
        if (!Get(L"error").empty())
        {
            area.h -= theme.row;
        }
    }
    else if (!text.empty() || tag == L"WSExpander" || tag == L"WSDrawer")
    {
        area.y += theme.row;
        area.h -= theme.row;
    }
    const int space = std::max(0, area.h - (int(count) - 1) * theme.gap);
    for (int i = 0; i < int(count); ++i)
    {
        slots_[i] = {area.x, area.y + int(i * space / count) + i * theme.gap, area.w,
                     int((i + 1) * space / count - i * space / count)};
    }
}

NimRect WSPanelBase::Slot(size_t index) const
{
    return index < slots_.size() ? slots_[index] : NimRect{};
}

bool WSPanelBase::Animated() const
{
    return (tag == L"WSSkeleton" || tag == L"WSLoading") && Flag(L"active", true);
}

bool WSPanelBase::Tick(WSClock::time_point now)
{
    phase_ = std::fmod(std::chrono::duration<double>(now.time_since_epoch()).count(), 1.4) / 1.4;
    return Animated();
}

bool WSPanelBase::Handle(const WSInput& e)
{
    if (tag == L"WSDrawer" && expanded_ && e.key == WSKey::Escape)
    {
        expanded_ = false;
        InvalidateArrange();
        Emit(L"change", 0, L"false");
        return true;
    }
    if (!e.Click() && e.key != WSKey::Enter && e.key != WSKey::Space)
    {
        return false;
    }
    if (tag == L"WSExpander" || tag == L"WSDrawer" || tag == L"WSInfoBar")
    {
        const int width = std::clamp(Integer(L"panelwidth", 280), 0, std::max(0, bounds_.w));
        const bool outside =
            tag == L"WSDrawer" && expanded_ &&
            (Get(L"side", L"right") == L"right" ? e.x < bounds_.Right() - width : e.x >= bounds_.x + width);
        if (e.Click() && !outside && e.y > bounds_.y + theme.row + theme.gap)
        {
            return false;
        }
        expanded_ = !expanded_;
        InvalidateArrange();
        Emit(L"change", int(expanded_), expanded_ ? L"true" : L"false");
        return true;
    }
    return false;
}

void WSPanelBase::Draw(NimCanvas& p)
{
    auto r = bounds_;
    int y = r.y + r.h / 2;
    if (tag == L"WSDivider")
    {
        if (Get(L"direction") == L"vertical")
        {
            p.Fill({r.x + r.w / 2, r.y, 1, r.h}, theme.line);
        }
        else
        {
            p.Fill({r.x, y, r.w, 1}, theme.line);
            if (!text.empty())
            {
                int w = p.Width(text, theme.font) + 20;
                p.Fill({r.x + (r.w - w) / 2, r.y, w, r.h}, theme.surface);
                Label(p, r, text, theme.muted, 1);
            }
        }
        return;
    }
    if (tag == L"WSAvatar" || tag == L"WSBadge")
    {
        int w = tag == L"WSAvatar" ? std::min(r.w, r.h)
                                   : std::min(r.w, std::max(r.h, p.Width(text, theme.font) + 18));
        int h = std::min(w, r.h);
        auto a = NimRect{r.x + (r.w - w) / 2, y - h / 2, w, h};
        WSPainter::RoundRect(p, a, h / 2, theme.accent);
        Label(p, a, text, 0xffffffff, 1, true);
        return;
    }
    if (tag == L"WSSkeleton")
    {
        if (!Animated())
        {
            return;
        }
        for (int i = 0; i < r.h; i += 24)
        {
            auto bar = NimRect{r.x + 4, r.y + i + 5, (r.w - 8) * (i ? 9 : 6) / 10, 14};
            WSPainter::RoundRect(p, bar, 6, Mix(theme.surface, theme.line, .55));
            p.Save(bar);
            const int x = r.x + int((r.w + 90) * phase_) - 90;
            WSPainter::Gradient(p, {x, bar.y, 45, bar.h}, 0x00ffffff, 0x66ffffff);
            WSPainter::Gradient(p, {x + 45, bar.y, 45, bar.h}, 0x66ffffff, 0x00ffffff);
            p.Restore();
        }
        return;
    }
    if (tag == L"WSLoading")
    {
        if (Animated())
        {
            p.Fill(r, theme.panel);
            int x = r.x + r.w / 2;
            p.Arc(x, y - 10, 12, phase_ * 6.283, 4.6, theme.accent);
            Dot(p, x, y - 10, 9, theme.panel);
            Label(p, {r.x, y + 6, r.w, theme.row}, text, theme.muted, 1);
        }
        return;
    }
    if (tag == L"WSInfoBar" || tag == L"WSToolTip")
    {
        if (!expanded_)
        {
            return;
        }
        WSPainter::RoundRect(p, r, theme.radius, theme.tint);
        WSPainter::Icon(p, {r.x + 10, y - 8, 16, 16}, L"info", theme.accent);
        Label(p, {r.x + 34, r.y, r.w - 64, r.h}, text, theme.ink);
        if (tag == L"WSInfoBar")
        {
            WSPainter::Icon(p, {r.Right() - 25, y - 8, 16, 16}, L"x", theme.muted);
        }
        return;
    }
    if (tag == L"WSFormItem")
    {
        Label(p, {r.x + theme.gap, r.y, Integer(L"labelwidth", 110), theme.row},
              text + (Flag(L"required") ? L" *" : L""));
        Label(p,
              {r.x + Integer(L"labelwidth", 110), r.Bottom() - theme.row, r.w - Integer(L"labelwidth", 110),
               theme.row},
              Get(L"error"), theme.error);
        return;
    }
    if (tag == L"WSCard")
    {
        WSPainter::Shadow(p, r.Inset(5, 5), theme.radius, 4, 0x22061325);
        WSPainter::RoundRect(p, r.Inset(5, 5), theme.radius, theme.panel);
    }
    if (tag == L"WSDrawer" && expanded_)
    {
        p.Fill(r, 0x33121d32);
        const int w = std::min(r.w, Integer(L"panelwidth", 280));
        if (Get(L"side", L"right") == L"right")
        {
            r.x = r.Right() - w;
        }
        r.w = w;
        p.Fill(r, theme.panel);
    }
    if (tag == L"WSExpander" || tag == L"WSDrawer")
    {
        WSPainter::Icon(p, {r.x + 6, r.y + theme.gap + theme.row / 2 - 8, 16, 16},
                        expanded_ ? L"chevron-down" : L"chevron-right", theme.accent);
        r.x += 20;
        r.w -= 20;
    }
    Label(p, {r.x + 12, r.y + theme.gap, r.w - 24, theme.row}, text, theme.ink, 0, true);
}
