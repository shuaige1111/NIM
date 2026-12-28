#include "WSWorkspace.h"

#include <numeric>
#include <sstream>

void WSWorkspace::Load()
{
    if (tag == L"WSSplitter")
    {
        bounds_ = {};
    }
    mode_ = Get(L"layout", tag == L"WSSplitter" ? L"split" : L"tabs");
    vertical_ = Get(L"direction") == L"vertical";
    collapsed_ = Flag(L"collapsed");
    floating_ = Flag(L"floating");
    drag_ = -1;
    edges_.clear();
    for (const auto& value : Split(Get(L"ratios")))
    {
        edges_.push_back(std::clamp(Parse(value, .5), 0., 1.));
    }
    std::sort(edges_.begin(), edges_.end());
    closed_.clear();
    order_.clear();
}

int WSWorkspace::Count() const
{
    return slots_.empty() ? int(items.size()) : int(slots_.size());
}

void WSWorkspace::Reopen(size_t i)
{
    if (i >= size_t(Count()))
    {
        return;
    }
    selected = int(i);
    closed_.erase(selected);
    if (tag == L"WSToolBox")
    {
        collapsed_ = false;
    }
    Refresh();
}

// 保存分隔位置和关闭状态，持久化位置由使用控件的应用决定。
std::wstring WSWorkspace::SaveLayout() const
{
    std::wostringstream s;
    s.imbue(std::locale::classic());
    s << mode_ << L' ' << selected << L' ' << collapsed_ << L' ' << floating_ << L' ' << offsetX_ << L' '
      << offsetY_;
    s << L' ' << edges_.size();
    for (auto v : edges_)
    {
        s << L' ' << v;
    }
    s << L' ' << closed_.size();
    for (auto i : closed_)
    {
        s << L' ' << i;
    }
    for (auto i : order_)
    {
        s << L' ' << i;
    }
    return s.str();
}

void WSWorkspace::RestoreLayout(const std::wstring& value)
{
    std::wistringstream s(value);
    s.imbue(std::locale::classic());
    std::wstring mode;
    int index, x, y, count;
    bool collapsed, floating;
    if (!(s >> mode >> index >> collapsed >> floating >> x >> y >> count) || count < 0 || count > 4096)
    {
        return;
    }
    std::vector<double> edges(count);
    for (auto& edge : edges)
    {
        if (!(s >> edge) || !(edge >= 0 && edge <= 1))
        {
            return;
        }
    }
    if (!std::is_sorted(edges.begin(), edges.end()) || !(s >> count) || count < 0 || count > 4096)
    {
        return;
    }
    std::set<int> closed;
    for (int i = 0, n; i < count; ++i)
    {
        if (!(s >> n) || n < 0)
        {
            return;
        }
        closed.insert(n);
    }
    std::vector<int> order;
    for (int n; s >> n;)
    {
        order.push_back(n);
    }
    auto sorted = order;
    std::sort(sorted.begin(), sorted.end());
    for (int i = 0; i < int(sorted.size()); ++i)
    {
        if (sorted[i] != i)
        {
            return;
        }
    }
    mode_ = mode;
    selected = index;
    collapsed_ = collapsed;
    floating_ = floating;
    offsetX_ = std::clamp(x, -100000, 100000);
    offsetY_ = std::clamp(y, -100000, 100000);
    edges_ = std::move(edges);
    closed_ = std::move(closed);
    order_ = std::move(order);
    Refresh();
}

void WSWorkspace::LayoutSplit(NimRect body, const std::vector<int>& open)
{
    const int n = int(open.size());
    const int length = vertical_ ? body.h : body.w;
    if (n <= 0 || length <= 0)
    {
        return;
    }
    if (int(edges_.size()) != n - 1)
    {
        edges_.clear();
        for (int i = 1; i < n; ++i)
        {
            edges_.push_back(double(i) / n);
        }
    }
    // 先预留全部分隔条，再分配内容空间，折叠到边缘后仍能拖回来。
    const int grip = std::min(6, length / n);
    const int available = length - (n - 1) * grip;
    int start = 0;
    for (int i = 0; i < n; ++i)
    {
        int end = i == n - 1 ? length : int(std::lround(edges_[i] * available)) + (i + 1) * grip;
        int extent = std::max(0, end - start - (i == n - 1 ? 0 : grip));
        if (!slots_.empty())
        {
            slots_[open[i]] = vertical_ ? NimRect{body.x, body.y + start, body.w, extent}
                                        : NimRect{body.x + start, body.y, extent, body.h};
        }
        if (i < n - 1)
        {
            grips_.push_back(vertical_ ? NimRect{body.x, body.y + end - grip, body.w, grip}
                                       : NimRect{body.x + end - grip, body.y, grip, body.h});
        }
        start = end;
    }
}

void WSWorkspace::LayoutTabs(NimRect body, const std::vector<int>& open)
{
    int n = int(open.size()), row = theme.row;
    int cols = mode_ == L"tile" ? int(std::ceil(std::sqrt(n))) : 1;
    int rows = std::max(1, (n + cols - 1) / cols);
    int width = std::min(180, std::max(1, body.w / n));
    for (int i = 0; i < n; ++i)
    {
        int id = open[i];
        labels_[id] = {body.x + i * width, bounds_.y, width, row};
        if (slots_.empty())
        {
            continue;
        }
        if (mode_ == L"tile")
        {
            int x = i % cols, y = i / cols;
            slots_[id] = {body.x + x * body.w / cols, body.y + y * body.h / rows, body.w / cols - 1,
                          body.h / rows - 1};
        }
        else if (mode_ == L"cascade")
        {
            int d = (i + n - 1 - int(std::find(open.begin(), open.end(), selected) - open.begin())) % n;
            int step = std::max(0, std::min({24, body.w / (2 * n), body.h / (2 * n)}));
            slots_[id] = {body.x + d * step, body.y + d * step, body.w - (n - 1) * step,
                          body.h - (n - 1) * step};
        }
        else if (id == selected)
        {
            slots_[id] = body;
        }
    }
    if (mode_ == L"split")
    {
        LayoutSplit(body, open);
    }
}

void WSWorkspace::Arrange(NimRect r, size_t count)
{
    // 用像素固定首尾面板，其他面板均分剩余空间，用户拖动后的尺寸继续生效。
    if (tag == L"WSSplitter" && count >= 2 && count <= 4096)
    {
        auto length = [this, count](NimRect area)
        {
            return std::max(0, (vertical_ ? area.h : area.w) - int(count - 1) * 6);
        };
        int now = length(r), before = length(bounds_);
        int first = Integer(L"leading", -1), last = Integer(L"trailing", -1);
        if (now > 0 && now != before && (first >= 0 || last >= 0))
        {
            if (before > 0 && edges_.size() == count - 1)
            {
                if (first >= 0)
                {
                    first = int(std::round(edges_.front() * before));
                }
                if (last >= 0)
                {
                    last = int(std::round((1 - edges_.back()) * before));
                }
            }
            if (count == 2 && first >= 0)
            {
                last = -1;
            }
            const int fixed = std::max(0, first) + std::max(0, last);
            const double scale = fixed > now ? double(now) / fixed : 1.;
            const int flexible = int(count) - (first >= 0) - (last >= 0);
            const double part = std::max(0., now - fixed * scale) / flexible;
            const bool preserve = before > 0 && edges_.size() == count - 1;
            const double left = first >= 0 ? std::max(0, first) * scale / now : 0.;
            const double right = last >= 0 ? 1. - last * scale / now : 1.;
            const double oldLeft = preserve && first >= 0 ? edges_.front() : 0.;
            const double oldRight = preserve && last >= 0 ? edges_.back() : 1.;
            edges_.resize(count - 1);
            for (int i = 0; i < int(edges_.size()); ++i)
            {
                if (i == 0 && first >= 0)
                {
                    edges_[i] = left;
                }
                else if (i == int(count) - 2 && last >= 0)
                {
                    edges_[i] = right;
                }
                else if (preserve && oldRight > oldLeft)
                {
                    edges_[i] = std::clamp(left + (edges_[i] - oldLeft) * (right - left) / (oldRight - oldLeft),
                                           left, std::max(left, right));
                }
                else
                {
                    edges_[i] = std::clamp(left + (i + 1 - (first >= 0)) * part / now, 0., 1.);
                }
            }
        }
    }
    WSWidget::Arrange(r, count);
    slots_.assign(count, {});
    const int n = Count(), row = theme.row;
    labels_.assign(n, {});
    grips_.clear();
    if (int(order_.size()) != n)
    {
        order_.resize(n);
        std::iota(order_.begin(), order_.end(), 0);
    }
    std::vector<int> open;
    for (auto id : order_)
    {
        if (!closed_.count(id))
        {
            open.push_back(id);
        }
    }
    if (std::find(open.begin(), open.end(), selected) == open.end())
    {
        selected = open.empty() ? -1 : open.front();
    }
    if (tag == L"WSDockWidget")
    {
        if (floating_)
        {
            r.w = std::max(0, r.w * 3 / 4);
            r.h = std::max(0, r.h * 3 / 4);
            r.x += std::clamp(offsetX_, 0, bounds_.w - r.w);
            r.y += std::clamp(offsetY_, 0, bounds_.h - r.h);
        }
        labels_.assign(1, {r.x, r.y, r.w, row});
        if (!collapsed_ && count)
        {
            slots_[0] = {r.x, r.y + row, r.w, r.h - row};
        }
        return;
    }
    if (open.empty())
    {
        return;
    }
    if (tag == L"WSSplitter")
    {
        return LayoutSplit(r, open);
    }
    if (tag == L"WSToolBox")
    {
        int rest = std::max(0, r.h - row * n);
        for (int i = 0; i < n; ++i)
        {
            labels_[i] = {r.x, r.y, r.w, row};
            r.y += row;
            if (i == selected && !collapsed_)
            {
                if (count)
                {
                    slots_[i] = {r.x, r.y, r.w, rest};
                }
                r.y += rest;
            }
        }
        return;
    }
    // 独立页签条可以分行，绘制和命中共用同一组矩形。
    if (tag == L"WSTabBar" && !count)
    {
        const int columns = std::clamp(Integer(L"columns", n), 1, n);
        const int rows = (int(open.size()) + columns - 1) / columns;
        for (int i = 0; i < int(open.size()); ++i)
        {
            const int x = i % columns, y = i / columns;
            const int left = x * r.w / columns, top = y * r.h / rows;
            labels_[open[i]] = {r.x + left, r.y + top, (x + 1) * r.w / columns - left,
                                (y + 1) * r.h / rows - top};
        }
        return;
    }
    const bool hidden = !Flag(L"showtabs", true);
    const bool bottom = Get(L"tabposition") == L"bottom";
    LayoutTabs({r.x, r.y + (hidden || bottom ? 0 : row), r.w, r.h - (hidden ? 0 : row)}, open);
    for (auto& label : labels_)
    {
        if (hidden)
        {
            label = {};
        }
        else if (bottom)
        {
            label.y = r.Bottom() - row;
        }
    }
}

void WSWorkspace::Draw(NimCanvas& p)
{
    if (tag == L"WSDockWidget")
    {
        if (labels_.empty())
        {
            return;
        }
        auto r = labels_[0];
        p.Fill(r, theme.panel);
        Label(p, {r.x + 8, r.y, r.w - 68, r.h}, text, theme.ink, 0, true);
        Button(p, {r.Right() - 58, r.y, 28, r.h}, floating_ ? L"▣" : L"□");
        Button(p, {r.Right() - 30, r.y, 30, r.h}, collapsed_ ? L"+" : L"−");
        return;
    }
    if (tag != L"WSSplitter")
    {
        for (int i = 0; i < int(labels_.size()); ++i)
        {
            auto r = labels_[i];
            if (r.w <= 0)
            {
                continue;
            }
            auto title = i < int(items.size()) ? items[i] : std::to_wstring(i + 1);
            if (Flag(L"closable") && r.w > 48)
            {
                Button(p, {r.Right() - 22, r.y, 22, r.h}, L"×");
                r.w -= 22;
            }
            if (Get(L"theme") == L"office")
            {
                const bool active = i == selected && !collapsed_;
                p.Fill(r, r.Has(mouseX_, mouseY_) ? theme.tint : active ? theme.surface : theme.panel);
                if (tag == L"WSToolBox")
                {
                    p.Fill({r.x, r.Bottom() - 1, r.w, 1}, theme.line);
                    Label(p, r.Inset(4, 0), title, theme.ink, 0, active);
                }
                else
                {
                    p.Stroke(r, theme.line);
                    const int pad = r.w < 95 ? 2 : 8;
                    Label(p, r.Inset(pad, 0), title, active ? theme.accent : theme.ink, 1);
                    if (active)
                    {
                        p.Fill({r.x, r.Bottom() - 2, r.w, 2}, theme.accent);
                    }
                }
            }
            else
            {
                Button(p, r, title, i == selected && !collapsed_);
            }
        }
    }
    for (auto r : grips_)
    {
        if (Get(L"theme") == L"office" && !r.Has(mouseX_, mouseY_))
        {
            p.Fill(r, theme.surface);
            continue;
        }
        p.Fill(r, r.Has(mouseX_, mouseY_) ? theme.tint : theme.panel);
        p.Fill(vertical_ ? NimRect{r.x + r.w / 2 - 12, r.y + 2, 24, 2}
                         : NimRect{r.x + 2, r.y + r.h / 2 - 12, 2, 24},
               theme.muted);
    }
}

bool WSWorkspace::DragDivider(const WSInput& event)
{
    if (drag_ < 0 || drag_ >= int(edges_.size()))
    {
        return false;
    }

    const int top = bounds_.y + (tag == L"WSSplitter" ? 0 : theme.row);
    const int length = vertical_ ? bounds_.Bottom() - top : bounds_.w;
    const int grip = std::min(6, length / (int(edges_.size()) + 1));
    const int available = std::max(1, length - int(edges_.size()) * grip);
    const int position = vertical_ ? event.y - top : event.x - bounds_.x;
    const double ratio = double(position - drag_ * grip - grip / 2) / available;
    const double left = drag_ ? edges_[drag_ - 1] : 0;
    const double right = drag_ + 1 < int(edges_.size()) ? edges_[drag_ + 1] : 1;
    edges_[drag_] = std::clamp(ratio, left, right);
    return true;
}

bool WSWorkspace::PressDivider(const WSInput& event)
{
    for (int i = 0; i < int(grips_.size()); ++i)
    {
        if (!grips_[i].Has(event.x, event.y))
        {
            continue;
        }
        if (event.type == WSType::Double)
        {
            const double left = i ? edges_[i - 1] : 0;
            const double right = i + 1 < int(edges_.size()) ? edges_[i + 1] : 1;
            edges_[i] = edges_[i] > left + 0.01 ? left : (left + right) / 2;
            Emit(L"layout", selected, SaveLayout());
        }
        else
        {
            drag_ = i;
        }
        return true;
    }
    return false;
}

void WSWorkspace::PressDock(const WSInput& event, NimRect title)
{
    if (event.x >= title.Right() - 30)
    {
        collapsed_ = !collapsed_;
    }
    else if (event.x >= title.Right() - 58 || event.type == WSType::Double)
    {
        floating_ = !floating_;
    }
    else
    {
        drag_ = -2;
        floating_ = true;
        startX_ = event.x - offsetX_;
        startY_ = event.y - offsetY_;
    }
    Emit(L"layout", 0, SaveLayout());
}

void WSWorkspace::PressTab(const WSInput& event, int index)
{
    auto rect = labels_[index];
    if (Flag(L"closable") && rect.w > 48 && event.x >= rect.Right() - 22)
    {
        closed_.insert(index);
        Emit(L"close", index);
        return;
    }

    collapsed_ = tag == L"WSToolBox" && Flag(L"collapsible", true) && selected == index && !collapsed_;
    selected = index;
    if (event.type == WSType::Double && tag == L"WSMdiArea" && Flag(L"doublelayout", true))
    {
        auto original = Get(L"layout", L"tile");
        if (original == L"tabs")
        {
            original = L"tile";
        }
        mode_ = mode_ == L"tabs" ? original : L"tabs";
    }
    Emit(L"select", index);
}

bool WSWorkspace::Handle(const WSInput& event)
{
    if (event.type == WSType::Cancel || event.type == WSType::Release)
    {
        if (drag_ == -2 && event.type == WSType::Release)
        {
            // 拖到容器边缘时回到停靠状态。
            const auto area = bounds_.Inset(10, 10);
            if (!area.Has(event.x, event.y))
            {
                floating_ = false;
                offsetX_ = offsetY_ = 0;
            }
        }
        if (drag_ != -1 && event.type == WSType::Release)
        {
            Emit(L"layout", selected, SaveLayout());
        }
        drag_ = -1;
        return true;
    }
    if (event.type == WSType::Move && drag_ == -2)
    {
        offsetX_ = event.x - startX_;
        offsetY_ = event.y - startY_;
        return true;
    }
    if (event.type == WSType::Move)
    {
        return DragDivider(event);
    }
    if (event.type == WSType::Key && (tag == L"WSTabBar" || tag == L"WSMdiArea" || tag == L"WSToolBox"))
    {
        const bool vertical = tag == L"WSToolBox";
        const bool previous = event.key == (vertical ? WSKey::Up : WSKey::Left);
        const bool next = event.key == (vertical ? WSKey::Down : WSKey::Right);
        if ((!previous && !next) || order_.empty())
        {
            return false;
        }
        const int size = int(order_.size());
        int pos = int(std::find(order_.begin(), order_.end(), selected) - order_.begin());
        for (int i = 0; i < size; ++i)
        {
            pos = (pos + size + (previous ? -1 : 1)) % size;
            if (closed_.count(order_[pos]))
            {
                continue;
            }
            selected = order_[pos];
            collapsed_ = false;
            Emit(L"select", selected);
            break;
        }
        return true;
    }
    if (!event.Click())
    {
        return false;
    }
    if (PressDivider(event))
    {
        return true;
    }

    for (int i = 0; i < int(labels_.size()); ++i)
    {
        if (!labels_[i].Has(event.x, event.y))
        {
            continue;
        }
        if (tag == L"WSDockWidget")
        {
            PressDock(event, labels_[i]);
        }
        else
        {
            PressTab(event, i);
        }
        return true;
    }
    return false;
}
