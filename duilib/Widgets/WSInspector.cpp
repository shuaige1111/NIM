#include "WSOverlay.h"
#include "WSMetadata.h"
#include "duilib/Accessibility/WSAccessibility.h"
#include "duilib/Portable/Renderer.h"

std::map<uintptr_t, WSInspector::Frame>& WSInspector::Frames()
{
    static thread_local std::map<uintptr_t, Frame> frames;
    return frames;
}

bool WSInspector::Enabled(uintptr_t window)
{
    return Frames().count(window) != 0;
}

bool WSInspector::Toggle(uintptr_t window)
{
#ifdef NIM_ENABLE_INSPECTOR
    if (!Frames().erase(window))
    {
        Frames()[window] = Frame{};
    }
    return true;
#else
    return false;
#endif
}

void WSInspector::Destroy(uintptr_t window)
{
    Frames().erase(window);
}

void WSInspector::Begin(uintptr_t window, NimRect region)
{
    if (!Enabled(window))
    {
        return;
    }
    auto& frame = Frames().at(window);
    if (!frame.accessibility)
    {
        frame.entries.clear();
    }
    frame.region = region;
    frame.start = WSWidget::WSClock::now();
    auto delta = std::chrono::duration<double>(frame.start - frame.previous).count();
    if (delta > 0)
    {
        frame.fps = 1. / delta;
    }
    frame.previous = frame.start;
}

void WSInspector::Record(WSWidget& w, double elapsed)
{
    if (!Enabled(w.window))
    {
        return;
    }
    auto& frame = Frames().at(w.window);
    auto r = w.Bounds();
    int depth = 0;
    for (auto parent = w.EventParent(); parent; parent = parent->EventParent())
    {
        ++depth;
    }
    if (frame.accessibility)
    {
        return;
    }
    frame.entries.push_back({w.weak_from_this(), r, w.Get(L"name", w.tag), elapsed, depth});
}

void WSInspector::Event(WSWidget& w, const WSChange& change)
{
    if (Enabled(w.window))
    {
        Frames().at(w.window).last = w.Get(L"name", w.tag) + L" · " + change.action;
    }
}

std::vector<WSInspector::Entry> WSInspector::Snapshot(uintptr_t window)
{
    if (!Enabled(window))
    {
        return {};
    }
    return Frames().at(window).entries;
}

bool WSInspector::Edit(uintptr_t window, const std::wstring& key, const std::wstring& value)
{
    if (Enabled(window))
    {
        if (auto item = Frames().at(window).selected.lock())
        {
            if (!WSMetadata::Property(item->tag, key) || !WSMetadata::Validate(item->tag, key, value))
            {
                return false;
            }
            item->Set(key, value);
            return true;
        }
    }
    return false;
}

// 检查模式点击目标控件只做拾取，按住 Ctrl 仍能操作被检查的界面。
bool WSInspector::Route(uintptr_t window, const WSInput& e)
{
    if (!Enabled(window) || e.ctrl)
    {
        return false;
    }
    auto& f = Frames().at(window);
    auto panel = f.panel;
    if (e.key == WSInput::Key::Escape)
    {
        Destroy(window);
        return true;
    }
    if (e.Click() && panel.Has(e.x, e.y) && e.y >= panel.y + 48 && e.y < panel.y + 82 &&
        WSAccessibility::Enabled())
    {
        f.accessibility = !f.accessibility;
        f.first = 0;
        f.selected.reset();
        return true;
    }
    if (!panel.Has(e.x, e.y))
    {
        if (!e.Click())
        {
            return false;
        }
        for (auto it = f.entries.rbegin(); it != f.entries.rend(); ++it)
        {
            if (it->rect.Has(e.x, e.y))
            {
                f.selected = it->item;
                f.first = std::max(0, int(f.entries.rend() - it) - 3);
                break;
            }
        }
        return true;
    }
    if (e.type == WSInput::Type::Wheel)
    {
        f.first = std::clamp(f.first + e.delta, 0, std::max(0, int(f.entries.size()) - 1));
    }
    if (e.Click())
    {
        if (e.y < panel.y + 38 && e.x > panel.Right() - 38)
        {
            Destroy(window);
        }
        else if (e.y >= panel.Bottom() - 40)
        {
            if (auto item = f.selected.lock())
            {
                if (e.x < panel.x + panel.w / 2)
                {
                    item->Set(L"density", item->theme.row == 24 ? L"comfortable" : L"compact");
                }
                else
                {
                    item->Set(L"accent", item->theme.accent == 0xff119e90 ? L"#465FD2" : L"#119E90");
                }
            }
        }
        else if (e.y >= panel.y + 84 && e.y < panel.Bottom() - 140)
        {
            int i = f.first + (e.y - panel.y - 84) / 24;
            if (i < int(f.entries.size()))
            {
                f.selected = f.entries[i].item;
            }
        }
    }
    return true;
}

void WSInspector::End(uintptr_t window, NimCanvas& p, NimRect client)
{
    if (!Enabled(window))
    {
        return;
    }
    auto& f = Frames().at(window);
    f.ms = std::chrono::duration<double, std::milli>(WSWidget::WSClock::now() - f.start).count();
    if (f.accessibility)
    {
        if (auto tree = WSAccessibility::Tree(window))
        {
            f.entries.clear();
            for (const auto& node : tree->Snapshot())
            {
                if (node.id == WSAccessibilityTree::Root)
                {
                    continue;
                }
                auto w = tree->Widget(node.id);
                auto title = std::wstring(WSAccessibility::RoleName(node.role)) + L" · " + node.name;
                if (node.state.focused)
                {
                    title = L"● " + title;
                }
                if (!node.state.enabled)
                {
                    title += L" [禁用]";
                }
                if (!node.state.password && !node.value.empty())
                {
                    title += L"  " + node.value.substr(0, 40);
                }
                f.entries.push_back({w, w ? w->Bounds() : NimRect{}, title, 0., node.depth - 1});
                if (w && w->tag == L"WSRangeSlider")
                {
                    for (int i = 1; i <= 2; ++i)
                    {
                        auto part = tree->Node(node.id + i);
                        if (part.id)
                        {
                            f.entries.push_back(
                                {w, w->Bounds(), part.name + L" " + part.value, 0., node.depth});
                        }
                    }
                }
            }
        }
    }
    auto item = f.selected.lock();
    if (item)
    {
        p.Fill(item->Bounds(), 0x2557d7ff);
        p.Stroke(item->Bounds(), 0xff10acca);
    }
    const int width = std::min(318, client.w);
    auto r = f.panel = NimRect{client.Right() - width, client.y, width, client.h};
    p.Fill(r, 0xff17233b);
    auto line = [&](int y, const std::wstring& text, uint32_t ink = 0xffddebff, int pad = 0)
    {
        p.Text({r.x + 14 + pad, y, r.w - 26 - pad, 24}, text, ink, 13);
    };
    line(r.y + 7, L"WSInspector    /    F12", 0xff77e4ca);
    WSPainter::Icon(p, {r.Right() - 28, r.y + 12, 16, 16}, L"x", 0xffccd5e8);
    line(r.y + 32, std::to_wstring(f.entries.size()) + L" controls    " +
                       std::to_wstring(int(f.ms * 100) / 100.).substr(0, 5) + L" ms    " +
                       std::to_wstring(int(f.fps)) + L" fps");
    line(r.y + 55,
         WSAccessibility::Enabled()
             ? (f.accessibility ? L"无障碍树    ·   点击返回控件树" : L"控件树    ·   点击查看无障碍树")
             : L"Ctrl + 单击操作控件，滚轮浏览层级",
         0xff9cafd0);
    int bottom = r.Bottom() - 140;
    for (int i = f.first, y = r.y + 84; i < int(f.entries.size()) && y + 24 <= bottom; ++i, y += 24)
    {
        const auto& entry = f.entries[i];
        bool active = item && entry.item.lock() == item;
        if (active)
        {
            p.Fill({r.x + 6, y, r.w - 12, 24}, 0xff30476d);
        }
        line(y,
             f.accessibility ? entry.name : entry.name + L"   " + std::to_wstring(int(entry.micros)) + L" µs",
             active ? 0xff77e4ca : 0xffdcdef4, std::min(60, entry.depth * 10));
    }
    p.Fill({r.x, bottom, r.w, 1}, 0xff3d4e6d);
    if (item)
    {
        auto bounds = item->Bounds();
        line(bottom + 4, item->tag + L"   " + std::to_wstring(int(item->scale * 100)) + L"%", 0xff77e4ca);
        line(bottom + 28, std::to_wstring(bounds.x) + L", " + std::to_wstring(bounds.y) + L"       " +
                              std::to_wstring(bounds.w) + L" × " + std::to_wstring(bounds.h));
        line(bottom + 51,
             L"margin " + item->Get(L"margin", L"0") + L"   padding " + item->Get(L"padding", L"0"));
    }
    line(bottom + 74, f.last, 0xff9cafd0);
    p.Text({r.x, r.Bottom() - 40, r.w / 2, 40}, L"切换密度", 0xff77e4ca, 13, 1);
    p.Text({r.x + r.w / 2, r.Bottom() - 40, r.w / 2, 40}, L"切换强调色", 0xff77e4ca, 13, 1);
}
