#include "duilib/Accessibility/WSAccessibility.h"
#include "WSOverlay.h"
#include "WSColorPanel.h"

std::map<uintptr_t, WSOverlay::Panel>& WSOverlay::Panels()
{
    static thread_local std::map<uintptr_t, Panel> panels;
    return panels;
}

void WSOverlay::Show(const std::shared_ptr<WSWidget>& anchor, std::vector<std::wstring> entries, Result result,
                     std::wstring title, bool modal, int width, NimRect anchorArea)
{
    Show(anchor, std::move(entries), std::move(result), std::move(title), modal, width, anchorArea, 0);
}

void WSOverlay::Show(const std::shared_ptr<WSWidget>& anchor, std::vector<std::wstring> entries, Result result,
                     std::wstring title, bool modal, int width, NimRect anchorArea, int initial)
{
    if (!anchor || entries.empty())
    {
        return;
    }
    Panel next;
    next.anchor = anchor;
    next.entries = std::move(entries);
    next.result = std::move(result);
    next.selected = std::clamp(initial, 0, int(next.entries.size()) - 1);
    next.first = std::max(0, next.selected - 5);
    next.title = std::move(title);
    next.modal = modal;
    next.width = width;
    next.anchorArea = anchorArea;
    Panels()[anchor->window] = std::move(next);
    anchor->InvalidateArrange();
}

void WSOverlay::ShowColors(const std::shared_ptr<WSWidget>& anchor, NimRect cell, const std::wstring& value,
                           bool list, int index, const std::vector<std::wstring>& choices, Result result)
{
    if (!anchor)
    {
        return;
    }
    Panel panel;
    panel.anchor = anchor;
    panel.anchorArea = cell;
    panel.result = std::move(result);
    panel.colors = std::make_shared<WSColorPanel>(value, list, index, choices, anchor->theme.accent);
    panel.colors->SetCopy(anchor->copy);
    Panels()[anchor->window] = std::move(panel);
    anchor->InvalidateArrange();
}

void WSOverlay::Destroy(uintptr_t window)
{
    Panels().erase(window);
    WSWidget::ClearFocus(window);
    WSShortcutManager::ClearWindow(window);
    WSInspector::Destroy(window);
    WSAccessibility::Destroy(window);
}

bool WSOverlay::Active(uintptr_t window)
{
    auto& panels = Panels();
    auto it = panels.find(window);
    if (it == panels.end())
    {
        return false;
    }
    if (it->second.anchor.expired())
    {
        panels.erase(it);
        return false;
    }
    return true;
}

void WSOverlay::Finish(uintptr_t window, int index)
{
    if (!Active(window))
    {
        return;
    }
    auto panel = std::move(Panels().at(window));
    Panels().erase(window);
    if (auto owner = panel.anchor.lock())
    {
        owner->InvalidateArrange();
        if (panel.result)
        {
            panel.result(index, index < 0 ? L"" : panel.entries.at(index));
        }
    }
}

void WSOverlay::Dismiss(uintptr_t window)
{
    Finish(window, -1);
}

bool WSOverlay::EditingColor(uintptr_t window)
{
    return Active(window) && Panels().at(window).colors != nullptr;
}

bool WSOverlay::Route(uintptr_t window, const WSInput& e)
{
    if (!Active(window))
    {
        return false;
    }
    auto& panel = Panels().at(window);
    auto owner = panel.anchor.lock();
    if (auto colors = panel.colors)
    {
        auto action = colors->Input(e);
        if (action == WSColorPanel::Action::Cancel)
        {
            Dismiss(window);
        }
        else if (action == WSColorPanel::Action::Apply)
        {
            panel.entries = {colors->Value()};
            Finish(window, 0);
        }
        else if (action == WSColorPanel::Action::Redraw)
        {
            owner->InvalidatePaint(panel.area);
        }
        return true;
    }
    const auto previous = panel.selected;
    const auto offset = panel.first;
    const int height = std::max(24, owner->theme.row);
    int count = int(panel.entries.size());
    int visible = std::max(1, panel.rows.h / height);
    if (e.key == WSInput::Key::Escape || e.type == WSInput::Type::Cancel)
    {
        Dismiss(window);
        return true;
    }
    if (e.key == WSInput::Key::Enter)
    {
        Finish(window, panel.selected);
        return true;
    }
    if (e.key == WSInput::Key::Up || e.key == WSInput::Key::Down)
    {
        panel.selected = std::clamp(panel.selected + (e.key == WSInput::Key::Up ? -1 : 1), 0, count - 1);
        panel.first = std::clamp(panel.first, std::max(0, panel.selected - visible + 1), panel.selected);
    }
    else if (e.type == WSInput::Type::Wheel)
    {
        panel.first = std::clamp(panel.first + e.delta, 0, std::max(0, count - visible));
        panel.selected =
            std::clamp(panel.selected, panel.first, std::min(count - 1, panel.first + visible - 1));
    }
    else if (e.type == WSInput::Type::Move || e.Click())
    {
        if (panel.rows.Has(e.x, e.y))
        {
            panel.selected = std::min(count - 1, panel.first + (e.y - panel.rows.y) / height);
            if (e.Click())
            {
                Finish(window, panel.selected);
                return true;
            }
        }
        else if (e.Click() &&
                 ((!panel.modal && !panel.area.Has(e.x, e.y)) ||
                  (panel.area.Has(e.x, e.y) && e.x > panel.area.Right() - 35 && e.y < panel.rows.y)))
        {
            Dismiss(window);
            return true;
        }
    }
    else if (e.type == WSInput::Type::Key && !panel.modal)
    {
        return false;
    }
    else
    {
        return true;
    }
    if (panel.selected != previous || panel.first != offset)
    {
        owner->InvalidatePaint(panel.area);
    }
    return true;
}

void WSOverlay::Paint(uintptr_t window, NimCanvas& p, NimRect client)
{
    if (!Active(window) || client.w < 48 || client.h < 48)
    {
        return;
    }
    auto& panel = Panels().at(window);
    auto owner = panel.anchor.lock();
    auto a = panel.anchorArea.w > 0 ? panel.anchorArea : owner->Bounds();
    auto t = owner->theme;
    if (panel.colors)
    {
        panel.area = panel.colors->Draw(p, t, client, a);
        return;
    }
    int step = std::max(24, t.row), header = panel.title.empty() ? 0 : step + 8;
    int n = std::min({int(panel.entries.size()), 12, std::max(1, (client.h - 24 - header) / step)});
    int width = std::min(client.w - 16, panel.width > 0 ? panel.width : std::max(205, a.w));
    int h = header + step * n + 12;
    int y = a.Bottom() + 5;
    if (y + h > client.Bottom() - 8)
    {
        y = a.y - h - 5;
    }
    int x = std::clamp(a.x, client.x + 8, client.Right() - width - 8);
    y = std::clamp(y, client.y + 8, std::max(client.y + 8, client.Bottom() - h - 8));
    if (panel.modal)
    {
        p.Fill(client, 0x55101624);
        x = client.x + (client.w - width) / 2;
        y = client.y + (client.h - h) / 2;
    }
    panel.area = {x, y, width, h};
    panel.rows = {x + 6, y + 6 + header, width - 12, n * step};
    WSPainter::Shadow(p, panel.area, t.radius, 8, 0x42040818);
    WSPainter::RoundRect(p, panel.area, t.radius, t.line);
    WSPainter::RoundRect(p, panel.area.Inset(1, 1), t.radius, t.surface);
    if (header)
    {
        p.Text({x + 16, y + 6, width - 54, header}, panel.title, t.ink, t.font + 1, 0, true);
        WSPainter::Icon(p, {x + width - 28, y + header / 2 - 2, 16, 16}, L"x", t.muted);
    }
    panel.first = std::clamp(panel.first, 0, int(panel.entries.size()) - n);
    for (int i = 0; i < n; ++i)
    {
        int j = i + panel.first;
        NimRect row{x + 6, panel.rows.y + i * step, width - 12, step};
        if (j == panel.selected)
        {
            WSPainter::RoundRect(p, row, t.radius, t.tint);
        }
        p.Text(row.Inset(10, 0), panel.entries[j], j == panel.selected ? t.accent : t.ink, t.font,
               panel.modal ? 1 : 0);
    }
}
