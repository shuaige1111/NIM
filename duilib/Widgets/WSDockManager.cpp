#include "WSAdvanced.h"
#include <sstream>

void WSDockManager::Load()
{
    panels_.clear();
    auto edges = Split(Get(L"edges"));
    for (auto& edge : edges)
    {
        Panel panel;
        panel.edge = edge == L"left"     ? Edge::Left
                     : edge == L"right"  ? Edge::Right
                     : edge == L"top"    ? Edge::Top
                     : edge == L"bottom" ? Edge::Bottom
                     : edge == L"float"  ? Edge::Float
                                         : Edge::Center;
        panel.size = std::clamp(Integer(L"panelsize", 210), 64, 4096);
        panels_.push_back(panel);
    }
    drag_ = resize_ = -1;
}

void WSDockManager::Dock(size_t index, Edge edge)
{
    if (index >= panels_.size())
    {
        return;
    }
    panels_[index].visible = true;
    panels_[index].edge = edge;
    selected = int(index);
    InvalidateArrange();
}

void WSDockManager::ShowPanel(size_t index, bool visible)
{
    if (index < panels_.size())
    {
        panels_[index].visible = visible;
        InvalidateArrange();
    }
}

std::wstring WSDockManager::SaveLayout() const
{
    std::wostringstream out;
    out << L"WS1 " << panels_.size() << L' ' << selected;
    for (const auto& panel : panels_)
    {
        out << L' ' << int(panel.edge) << L' ' << panel.visible << L' ' << panel.x << L' ' << panel.y << L' '
            << panel.size;
    }
    return out.str();
}

bool WSDockManager::RestoreLayout(const std::wstring& data)
{
    std::wistringstream in(data);
    std::wstring version;
    int active;
    size_t count;
    if (!(in >> version >> count >> active) || version != L"WS1" || !count || count > 1024 || active < 0 ||
        size_t(active) >= count || (!panels_.empty() && panels_.size() != count))
    {
        return false;
    }
    std::vector<Panel> result(count);
    for (auto& panel : result)
    {
        int edge;
        if (!(in >> edge >> panel.visible >> panel.x >> panel.y >> panel.size) || edge < 0 || edge > 5 ||
            panel.size < 32 || panel.size > 32767)
        {
            return false;
        }
        panel.edge = Edge(edge);
    }
    in >> std::ws;
    if (!in.eof())
    {
        return false;
    }
    selected = active;
    panels_.swap(result);
    drag_ = resize_ = -1;
    InvalidateArrange();
    return true;
}

// 每个边缘面板只占用剩余空间的一部分，给中间文档区留出最小尺寸。
void WSDockManager::Place(Panel& panel, NimRect& rest)
{
    auto r = rest;
    auto edge = panel.edge;
    bool horizontal = edge == Edge::Left || edge == Edge::Right;
    bool end = edge == Edge::Right || edge == Edge::Bottom;
    if (edge == Edge::Float)
    {
        r = bounds_;
        r.w = std::min(r.w, panel.size);
        r.h = std::min(r.h, std::max(130, panel.size * 3 / 4));
        r.x += std::clamp(panel.x, 0, std::max(0, bounds_.w - r.w));
        r.y += std::clamp(panel.y, 0, std::max(0, bounds_.h - r.h));
    }
    else if (horizontal)
    {
        r.w = std::min(panel.size, std::max(0, rest.w - 70));
        if (end)
        {
            r.x = rest.Right() - r.w;
        }
        panel.grip = {end ? r.x - 6 : r.Right(), r.y, 6, r.h};
        rest.w -= r.w + 6;
        if (!end)
        {
            rest.x += r.w + 6;
        }
    }
    else
    {
        r.h = std::min(panel.size, std::max(0, rest.h - 70));
        if (end)
        {
            r.y = rest.Bottom() - r.h;
        }
        panel.grip = {r.x, end ? r.y - 6 : r.Bottom(), r.w, 6};
        rest.h -= r.h + 6;
        if (!end)
        {
            rest.y += r.h + 6;
        }
    }
    panel.title = {r.x, r.y, r.w, theme.row};
    panel.content = {r.x, r.y + theme.row, r.w, r.h - theme.row};
}

void WSDockManager::Arrange(NimRect area, size_t children)
{
    WSWidget::Arrange(area, children);
    panels_.resize(children);
    auto rest = area;
    std::vector<int> center;
    for (int i = 0; i < int(children); ++i)
    {
        auto& panel = panels_[i];
        panel.title = panel.content = panel.grip = {};
        if (!panel.visible)
        {
            continue;
        }
        if (panel.edge == Edge::Center)
        {
            center.push_back(i);
        }
        else
        {
            Place(panel, rest);
        }
    }
    if (center.empty())
    {
        return;
    }
    if (std::find(center.begin(), center.end(), selected) == center.end())
    {
        selected = center.front();
    }
    int n = int(center.size());
    for (int k = 0; k < n; ++k)
    {
        panels_[center[k]].title = {rest.x + rest.w * k / n, rest.y, rest.w / n, theme.row};
    }
    panels_[selected].content = {rest.x, rest.y + theme.row, rest.w, rest.h - theme.row};
}

NimRect WSDockManager::Slot(size_t i) const
{
    return i < panels_.size() ? panels_[i].content : NimRect{};
}

void WSDockManager::Draw(NimCanvas& p)
{
    for (int i = 0; i < int(panels_.size()); ++i)
    {
        auto& panel = panels_[i];
        auto title = panel.title;
        if (title.w <= 0)
        {
            continue;
        }
        p.Fill(panel.grip, panel.grip.Has(mouseX_, mouseY_) ? theme.accent : theme.line);
        p.Fill(title, i == selected ? theme.tint : theme.panel);
        Label(p, {title.x + 9, title.y, title.w - 36, title.h},
              i < int(items.size()) ? items[i] : std::to_wstring(i + 1), theme.ink, 0, true);
        WSPainter::Icon(p, {title.Right() - 21, title.y + title.h / 2 - 7, 14, 14}, L"x", theme.muted);
    }
    if (drag_ >= 0)
    {
        auto a = bounds_.Inset(2, 2);
        p.Stroke(a, theme.accent);
        WSPainter::Icon(p, {a.Right() - 30, a.y + 2, 24, 24}, L"move", theme.accent);
    }
}

bool WSDockManager::Handle(const WSInput& e)
{
    if (e.type == WSType::Cancel || e.type == WSType::Blur)
    {
        drag_ = resize_ = -1;
        return false;
    }
    if (e.Click())
    {
        for (int i = int(panels_.size()) - 1; i >= 0; --i)
        {
            auto& panel = panels_[i];
            if (panel.grip.Has(e.x, e.y))
            {
                resize_ = i;
                x_ = e.x;
                y_ = e.y;
                return true;
            }
            if (panel.title.Has(e.x, e.y))
            {
                if (e.x >= panel.title.Right() - 25)
                {
                    ShowPanel(i, false);
                    Emit(L"close", i);
                    return true;
                }
                if (e.type == WSType::Double)
                {
                    Dock(i, panel.edge == Edge::Center ? Edge::Float : Edge::Center);
                    Emit(L"layout", i, SaveLayout());
                    return true;
                }
                selected = i;
                drag_ = i;
                x_ = e.x;
                y_ = e.y;
                target_ = panel.edge;
                InvalidateArrange();
                return true;
            }
        }
    }
    if (e.type == WSType::Move && resize_ >= 0 && resize_ < int(panels_.size()))
    {
        auto& panel = panels_[resize_];
        int delta = panel.edge == Edge::Left    ? e.x - x_
                    : panel.edge == Edge::Right ? x_ - e.x
                    : panel.edge == Edge::Top   ? e.y - y_
                                                : y_ - e.y;
        panel.size = std::clamp(panel.size + delta, 64, 8192);
        x_ = e.x;
        y_ = e.y;
        InvalidateArrange();
        return true;
    }
    if (e.type == WSType::Move && drag_ >= 0 && drag_ < int(panels_.size()) &&
        std::abs(e.x - x_) + std::abs(e.y - y_) > 5)
    {
        target_ = e.x < bounds_.x + 48          ? Edge::Left
                  : e.x > bounds_.Right() - 48  ? Edge::Right
                  : e.y < bounds_.y + 48        ? Edge::Top
                  : e.y > bounds_.Bottom() - 48 ? Edge::Bottom
                  : e.shift                     ? Edge::Float
                                                : Edge::Center;
        return true;
    }
    if (e.type == WSType::Release)
    {
        int index = drag_ >= 0 ? drag_ : resize_;
        if (drag_ >= 0 && drag_ < int(panels_.size()))
        {
            if (target_ == Edge::Float)
            {
                panels_[drag_].x = e.x - bounds_.x - 48;
                panels_[drag_].y = e.y - bounds_.y - 10;
            }
            Dock(drag_, target_);
        }
        drag_ = resize_ = -1;
        if (index >= 0)
        {
            Emit(L"layout", index, SaveLayout());
        }
        return index >= 0;
    }
    return false;
}
