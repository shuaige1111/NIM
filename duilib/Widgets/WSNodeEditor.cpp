#include "WSAdvanced.h"

int WSNodeEditor::Find(const std::wstring& id) const
{
    auto it = std::find_if(nodes_.begin(), nodes_.end(),
                           [&](const auto& n)
                           {
                               return id == n.id;
                           });
    return it == nodes_.end() ? -1 : int(it - nodes_.begin());
}

bool WSNodeEditor::Add(Node n)
{
    if (n.id.empty() || Find(n.id) >= 0 || !std::isfinite(n.x) || !std::isfinite(n.y))
    {
        return false;
    }
    nodes_.push_back(std::move(n));
    InvalidatePaint(bounds_);
    return true;
}

bool WSNodeEditor::Connect(const std::wstring& from, const std::wstring& to)
{
    if (from == to || Find(from) < 0 || Find(to) < 0 || !links_.emplace(from, to).second)
    {
        return false;
    }
    Refresh();
    return true;
}

bool WSNodeEditor::Remove(const std::wstring& id)
{
    int index = Find(id);
    if (index < 0)
    {
        return false;
    }
    for (auto it = links_.begin(); it != links_.end();)
    {
        if (it->first == id || it->second == id)
        {
            it = links_.erase(it);
        }
        else
        {
            ++it;
        }
    }
    nodes_.erase(nodes_.begin() + index);
    selected = drag_ = link_ = -1;
    Refresh();
    return true;
}

const std::vector<WSNodeEditor::Node>& WSNodeEditor::Nodes() const
{
    return nodes_;
}

const std::set<std::pair<std::wstring, std::wstring>>& WSNodeEditor::Links() const
{
    return links_;
}

void WSNodeEditor::Reset()
{
    scale_ = 1;
    dx_ = dy_ = 0;
    drag_ = link_ = selected = -1;
    Refresh();
}

void WSNodeEditor::Load()
{
    nodes_.clear();
    links_.clear();
    for (auto& row : Split(Get(L"nodes"), L';'))
    {
        auto parts = Split(row);
        if (parts.size() == 4)
        {
            Add({parts[0], parts[1], Parse(parts[2], 0), Parse(parts[3], 0)});
        }
    }
    for (auto& link : Split(Get(L"links"), L';'))
    {
        auto ids = Split(link);
        if (ids.size() == 2)
        {
            Connect(ids[0], ids[1]);
        }
    }
    Reset();
}

NimRect WSNodeEditor::Rect(const Node& n) const
{
    return {bounds_.x + int(std::clamp(n.x * scale_ + dx_, -1e6, 1e6)),
            bounds_.y + int(std::clamp(n.y * scale_ + dy_, -1e6, 1e6)), int(144 * scale_), int(68 * scale_)};
}

// 连线端点和鼠标命中统一使用视口变换后的节点矩形。
void WSNodeEditor::Draw(NimCanvas& p)
{
    p.Fill(bounds_, theme.panel);
    int step = std::max(12, int(26 * scale_));
    for (int x = bounds_.x + int(std::fmod(dx_, step)); x < bounds_.Right(); x += step)
    {
        for (int y = bounds_.y + int(std::fmod(dy_, step)); y < bounds_.Bottom(); y += step)
        {
            p.Fill({x, y, 2, 2}, theme.line);
        }
    }
    auto link = [&](NimRect a, int x, int y)
    {
        int start = a.Right(), mid = a.y + a.h / 2;
        double d = std::max(32., std::abs(x - start) * .45);
        WSPath curve;
        curve.Move(start, mid).Cubic(start + d, mid, x - d, y, x, y).Draw(p, theme.accent, 2);
    };
    for (const auto& pair : links_)
    {
        auto b = Rect(nodes_[Find(pair.second)]);
        link(Rect(nodes_[Find(pair.first)]), b.x, b.y + b.h / 2);
    }
    if (link_ >= 0)
    {
        link(Rect(nodes_[link_]), mouseX_, mouseY_);
    }
    for (int i = 0; i < int(nodes_.size()); ++i)
    {
        auto a = Rect(nodes_[i]);
        if (a.Right() + 10 < bounds_.x || a.x - 10 > bounds_.Right() || a.Bottom() < bounds_.y ||
            a.y > bounds_.Bottom())
        {
            continue;
        }
        WSPainter::Shadow(p, a, 8, 4, 0x20082241);
        WSPainter::RoundRect(p, a, 8, i == selected ? theme.accent : theme.line);
        WSPainter::RoundRect(p, a.Inset(2, 2), 6, theme.surface);
        Label(p, {a.x + 10, a.y, a.w - 20, a.h * 2 / 3}, nodes_[i].title, theme.ink, 1, true);
        Label(p, {a.x + 9, a.y + a.h / 2, a.w - 18, a.h / 2}, nodes_[i].id, theme.muted, 1);
        for (int x : {a.x, a.Right()})
        {
            Dot(p, x, a.y + a.h / 2, 6, theme.accent);
            Dot(p, x, a.y + a.h / 2, 3, theme.surface);
        }
    }
}

bool WSNodeEditor::Handle(const WSInput& e)
{
    auto port = [&](int x, int y)
    {
        return std::abs(e.x - x) < 11 && std::abs(e.y - y) < 11;
    };
    if (e.type == WSType::Cancel || e.type == WSType::Blur || e.key == WSKey::Escape)
    {
        drag_ = link_ = -1;
        return true;
    }
    if (e.key == WSKey::Delete && selected >= 0 && selected < int(nodes_.size()))
    {
        auto id = nodes_[selected].id;
        Remove(id);
        Emit(L"remove", -1, id);
        return true;
    }
    if (e.type == WSType::Wheel)
    {
        double next = std::clamp(scale_ * (e.delta > 0 ? .9 : 1. / .9), .5, 2.5);
        const int x = e.x - bounds_.x, y = e.y - bounds_.y;
        dx_ = x - (x - dx_) * next / scale_;
        dy_ = y - (y - dy_) * next / scale_;
        scale_ = next;
        Emit(L"zoom", -1, Format(scale_));
        return true;
    }
    if (e.Click())
    {
        x_ = e.x;
        y_ = e.y;
        for (int i = int(nodes_.size()) - 1; i >= 0; --i)
        {
            auto r = Rect(nodes_[i]);
            if (port(r.Right(), r.y + r.h / 2))
            {
                link_ = i;
                return true;
            }
            if (r.Has(e.x, e.y))
            {
                drag_ = selected = i;
                Emit(L"select", i, nodes_[i].id);
                return true;
            }
        }
        if (e.type == WSType::Double)
        {
            Reset();
        }
        else
        {
            drag_ = -2;
            selected = -1;
        }
        return true;
    }
    if (e.type == WSType::Move && drag_ != -1)
    {
        if (drag_ == -2)
        {
            dx_ += e.x - x_;
            dy_ += e.y - y_;
        }
        else
        {
            nodes_[drag_].x += (e.x - x_) / scale_;
            nodes_[drag_].y += (e.y - y_) / scale_;
        }
        x_ = e.x;
        y_ = e.y;
        return true;
    }
    if (e.type == WSType::Release)
    {
        if (link_ >= 0)
        {
            for (int i = 0; i < int(nodes_.size()); ++i)
            {
                auto r = Rect(nodes_[i]);
                if (port(r.x, r.y + r.h / 2) && Connect(nodes_[link_].id, nodes_[i].id))
                {
                    Emit(L"connect", link_, nodes_[i].id, i);
                    break;
                }
            }
        }
        if (drag_ >= 0)
        {
            auto& n = nodes_[drag_];
            Emit(L"move", drag_, n.id, -1, n.x, n.y);
        }
        drag_ = link_ = -1;
        return true;
    }
    return false;
}
