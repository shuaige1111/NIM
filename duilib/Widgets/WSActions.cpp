#include "WSActions.h"

bool WSActions::Vertical() const
{
    return tag == L"WSSideNav" || tag == L"WSContextMenu" || Get(L"direction") == L"vertical";
}

void WSActions::Load()
{
    checked = Flag(L"checked");
    icons_ = Split(Get(L"icons"));
    groups_ = Split(Get(L"groups"), L';');
    colors_.clear();
    for (auto& s : Split(Get(L"colors")))
    {
        colors_.push_back(Color(s, theme.accent));
    }
    first_ = page_ = 0;
    if (tag == L"WSRibbonBar" && !groups_.empty())
    {
        SwitchPage(Integer(L"page"));
    }
}

void WSActions::SwitchPage(int page)
{
    page_ = std::clamp(page, 0, std::max(0, int(groups_.size()) - 1));
    if (!groups_.empty())
    {
        items = Split(groups_[page_]);
    }
    selected = -1;
}

void WSActions::Draw(NimCanvas& p)
{
    auto r = bounds_;
    if (tag == L"WSSwitch")
    {
        int x = r.x + 11, y = r.y + r.h / 2;
        auto color = checked ? theme.accent : theme.muted;
        p.Fill({x, y - 10, 18, 20}, color);
        Dot(p, x, y, 10, color);
        Dot(p, x + 18, y, 10, color);
        Dot(p, checked ? x + 18 : x, y, 7, 0xffffffff);
        Label(p, {x + 36, r.y, r.w - 48, r.h}, text);
        return;
    }
    if (tag == L"WSRibbonBar" && !groups_.empty())
    {
        auto names = Split(Get(L"categories"));
        int width = std::max(1, std::min(124, r.w / int(groups_.size())));
        for (int i = 0; i < int(groups_.size()); ++i)
        {
            Button(p, {r.x + i * width, r.y, width, theme.row},
                   i < int(names.size()) ? names[i] : std::to_wstring(i + 1), page_ == i);
        }
        r.y += theme.row;
        r.h -= theme.row;
    }
    int n = int(items.size());
    cells_.assign(n, {});
    if (!n)
    {
        Label(p, r.Inset(8, 0), text);
        return;
    }
    int tabX = r.x;
    const bool dockTabs = tag == L"WSSegmented" && Get(L"appearance") == L"dock";
    for (int i = 0; i < n; ++i)
    {
        auto cell = Vertical() ? NimRect{r.x, r.y + (i - first_) * theme.row, r.w, theme.row}
                               : NimRect{r.x + i * r.w / n, r.y, (i + 1) * r.w / n - i * r.w / n, r.h};
        if (dockTabs)
        {
            const int width = std::min(std::max(1, r.w / n), p.Width(items[i], theme.font) + 24);
            cell = {tabX, r.y, std::max(0, std::min(width, r.Right() - tabX)), r.h};
            tabX += width;
        }
        cells_[i] = cell;
        if (cell.Bottom() <= r.y || cell.y >= r.Bottom())
        {
            continue;
        }
        bool active = i == selected;
        bool hover = cell.Has(mouseX_, mouseY_);
        if (dockTabs)
        {
            p.Fill(cell, hover ? theme.tint : theme.surface);
            if (active)
            {
                p.Stroke(cell, theme.line);
            }
            Label(p, cell, items[i], theme.ink, 1);
        }
        else if (tag == L"WSLegend" || tag == L"WSSteps")
        {
            int mid = cell.y + cell.h / 2;
            uint32_t c = i < int(colors_.size()) ? colors_[i] : theme.accent;
            if (tag == L"WSSteps")
            {
                if (i > selected)
                {
                    c = theme.muted;
                }
                Dot(p, cell.x + 15, mid, 10, c);
                if (i < selected)
                {
                    CheckMark(p, cell.x + 15, mid, theme.surface);
                }
                else
                {
                    Label(p, {cell.x + 4, mid - 11, 22, 22}, std::to_wstring(i + 1), theme.surface, 1, true);
                }
            }
            else
            {
                p.Fill({cell.x + 8, mid - 5, 12, 10}, c);
            }
            Label(p, {cell.x + 30, cell.y, cell.w - 32, cell.h}, items[i], theme.ink, 0, active);
        }
        else if (tag == L"WSSegmented" && Get(L"theme") == L"office")
        {
            p.Fill(cell, active ? theme.accent : hover ? theme.tint : theme.surface);
            p.Stroke(cell, active ? theme.accent : theme.line);
            Label(p, cell, items[i], active ? 0xffffffff : theme.ink, 1);
        }
        else if (Vertical())
        {
            if (active || hover)
            {
                p.Fill(cell, active ? theme.tint : theme.panel);
            }
            if (active)
            {
                p.Fill({cell.x, cell.y, 3, cell.h}, theme.accent);
            }
            auto prefix = i < int(icons_.size()) ? icons_[i] + L"  " : L"";
            Label(p, cell.Inset(10, 0), prefix + items[i], active ? theme.accent : theme.ink);
        }
        else if (tag == L"WSRibbonBar" && i < int(icons_.size()) && cell.h >= 44)
        {
            if (hover)
            {
                p.Fill(cell, theme.tint);
            }
            p.Text({cell.x, cell.y, cell.w, cell.h - 21}, icons_[i], theme.accent, 20, 1);
            Label(p, {cell.x, cell.Bottom() - 21, cell.w, 21}, items[i], theme.ink, 1);
        }
        else
        {
            auto prefix = i < int(icons_.size()) ? icons_[i] + L" " : L"";
            Button(p, cell.Inset(1, 1), prefix + items[i], active && tag != L"WSStatusBar");
            if (i < n - 1 && tag == L"WSBreadcrumb")
            {
                Label(p, {cell.Right() - 12, cell.y, 12, cell.h}, L"›", theme.muted);
            }
            else if (i > 0)
            {
                p.Fill({cell.x, cell.y + 5, 1, cell.h - 10}, theme.line);
            }
        }
    }
}

void WSActions::Select(int i)
{
    if (tag == L"WSSwitch")
    {
        checked = !checked;
        props_[L"checked"] = checked ? L"true" : L"false";
        Emit(L"change", int(checked), checked ? L"true" : L"false");
        return;
    }
    if (i < 0 || i >= int(items.size()))
    {
        return;
    }
    selected = i;
    props_[L"index"] = std::to_wstring(selected);
    Emit(L"command", i, items[i], page_);
}

bool WSActions::Handle(const WSInput& e)
{
    if (e.Click())
    {
        if (tag == L"WSSwitch")
        {
            Select(0);
            return true;
        }
        if (tag == L"WSRibbonBar" && !groups_.empty() && e.y < bounds_.y + theme.row)
        {
            int page = (e.x - bounds_.x) / std::max(1, std::min(124, bounds_.w / int(groups_.size())));
            if (page < int(groups_.size()))
            {
                SwitchPage(page);
                Emit(L"page", page);
            }
            return true;
        }
        for (int i = 0; i < int(cells_.size()); ++i)
        {
            if (cells_[i].Has(e.x, e.y))
            {
                Select(i);
                return true;
            }
        }
    }
    if (e.type == WSType::Wheel && Vertical())
    {
        first_ = std::clamp(first_ + e.delta, 0,
                            std::max(0, int(items.size()) - std::max(1, bounds_.h / theme.row)));
        return true;
    }
    if (e.key == WSKey::Enter || e.key == WSKey::Space)
    {
        Select(selected);
        return true;
    }
    int d = (e.key == WSKey::Down || e.key == WSKey::Right) ? 1
            : (e.key == WSKey::Left || e.key == WSKey::Up)  ? -1
                                                            : 0;
    if (d && !items.empty())
    {
        selected = (selected + d + int(items.size())) % int(items.size());
        // 页签用方向键切换时也需要通知内容页。
        if (tag == L"WSSegmented" || tag == L"WSSideNav")
        {
            Select(selected);
        }
        if (Vertical())
        {
            first_ =
                std::clamp(first_, std::max(0, selected - std::max(1, bounds_.h / theme.row) + 1), selected);
        }
        return true;
    }
    return false;
}
