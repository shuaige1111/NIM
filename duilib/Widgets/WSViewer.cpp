#include "WSViewer.h"

void WSViewer::Load()
{
    Reset();
}

void WSViewer::Images(std::vector<WSImage> images)
{
    frames_ = std::move(images);
    Reset();
}

void WSViewer::Reset()
{
    transforms_.assign(std::max<size_t>(1, frames_.size()), {});
    drag_ = -1;
    Refresh();
}

int WSViewer::Panels() const
{
    return tag == L"WSImageGallery" ? std::max(1, int(frames_.size())) : 1;
}

NimRect WSViewer::Panel(int i) const
{
    int cols = std::clamp(Integer(L"columns", int(std::ceil(std::sqrt(Panels())))), 1, Panels());
    int rows = (Panels() + cols - 1) / cols;
    int w = bounds_.w / cols, h = bounds_.h / rows;
    return {bounds_.x + i % cols * w, bounds_.y + i / cols * h, w, h};
}

void WSViewer::Draw(NimCanvas& p)
{
    p.Fill(bounds_, theme.panel);
    if (render)
    {
        render(p, bounds_);
    }
    for (int i = 0; i < Panels(); ++i)
    {
        auto a = Panel(i);
        if (a.w <= 0 || a.h <= 0)
        {
            continue;
        }
        p.Save(a);
        if (i < int(frames_.size()))
        {
            const auto& f = frames_[i];
            auto t = transforms_[Id(i)];
            if (f.width > 0 && f.width <= 65535 && f.height > 0 && f.height <= 65535 &&
                f.pixels.size() == size_t(f.width) * f.height)
            {
                double fit = std::min(double(a.w) / f.width, double(a.h) / f.height) * t.zoom;
                int w = std::max(1, int(f.width * fit)), h = std::max(1, int(f.height * fit));
                p.Pixels({a.x + (a.w - w) / 2 + int(t.x), a.y + (a.h - h) / 2 + int(t.y), w, h},
                         f.pixels.data(), f.width, f.height);
            }
            if (!f.caption.empty())
            {
                NimRect caption{a.x, a.Bottom() - theme.row, a.w, theme.row};
                p.Fill(caption, 0xaa18232a);
                Label(p, caption.Inset(7, 0), f.caption, 0xffffffff);
            }
        }
        else if (!render)
        {
            Label(p, a, text.empty() ? L"暂无画面" : text, theme.muted, 1);
        }
        if (Panels() > 1)
        {
            p.Stroke(a, i == selected ? theme.accent : theme.line);
        }
        p.Restore();
    }
    if (overlay)
    {
        overlay(p, bounds_);
    }
}

bool WSViewer::Handle(const WSInput& e)
{
    if (input && input(e))
    {
        return true;
    }
    if (e.type == WSType::Release || e.type == WSType::Cancel)
    {
        drag_ = -1;
        return true;
    }
    if (transforms_.empty())
    {
        return false;
    }
    if (e.type == WSType::Move && drag_ >= 0)
    {
        auto& t = transforms_[Id(drag_)];
        t.x += e.x - x_;
        t.y += e.y - y_;
        x_ = e.x;
        y_ = e.y;
        Emit(L"pan", drag_, L"", -1, t.x, t.y);
        return true;
    }
    for (int i = 0; i < Panels(); ++i)
    {
        auto r = Panel(i);
        if (!r.Has(e.x, e.y))
        {
            continue;
        }
        auto& t = transforms_[Id(i)];
        if (e.type == WSType::Double)
        {
            t = {};
            drag_ = -1;
            Emit(L"reset", i);
            return true;
        }
        if (e.Click())
        {
            drag_ = selected = i;
            x_ = e.x;
            y_ = e.y;
            Emit(L"select", i);
            return true;
        }
        if (e.type == WSType::Wheel)
        {
            double zoom = std::clamp(t.zoom * (e.delta > 0 ? .8 : 1.25), .05, 64.);
            double px = e.x - r.x - r.w * .5, py = e.y - r.y - r.h * .5;
            t.x = px - (px - t.x) * zoom / t.zoom;
            t.y = py - (py - t.y) * zoom / t.zoom;
            t.zoom = zoom;
            Emit(L"zoom", i, Format(zoom));
            return true;
        }
    }
    return false;
}
