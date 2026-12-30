#include "WSComponents.h"

class WSButtonPresenter final
{
  public:
    static WSActionButton::Presenter& Current()
    {
        thread_local WSActionButton::Presenter presenter;
        return presenter;
    }
};
void WSActionButton::SetPresenter(Presenter presenter)
{
    WSButtonPresenter::Current() = std::move(presenter);
}

bool WSActionButton::Checked() const
{
    return Command() ? Command()->Checked() : checked_;
}

void WSActionButton::Load()
{
    checked_ = Flag(L"checked");
    down_ = false;
    if (tag == L"WSRating")
    {
        selected = std::clamp(Integer(L"value", 0), 0, std::clamp(Integer(L"max", 5), 1, 10));
    }
}

bool WSActionButton::UpdateProperty(const std::wstring& key, const std::wstring& value)
{
    if (key == L"text")
    {
        text = value;
        return true;
    }
    if (key == L"checked")
    {
        checked_ = Flag(key);
        return true;
    }
    return false;
}

bool WSActionButton::Animated() const
{
    return hover_.Active();
}

bool WSActionButton::Tick(WSClock::time_point)
{
    return true;
}

void WSActionButton::Choose(int index)
{
    if (index >= 0 && index < int(items.size()))
    {
        selected = index;
        Publish({L"command", index, -1, items[index]});
        Refresh();
    }
}

// 弹层回调保存弱引用，关闭所在页面后不再执行命令。
void WSActionButton::Expand()
{
    const bool modal = tag == L"WSMessageBox" || tag == L"WSDialog";
    auto entries = items;
    if (tag == L"WSMenuBar")
    {
        auto groups = Split(Get(L"groups"), L';');
        if (selected >= 0 && selected < int(groups.size()))
        {
            entries = Split(groups[selected]);
        }
    }
    if (entries.empty())
    {
        entries = modal ? std::vector<std::wstring>{L"确定", L"取消"} : std::vector<std::wstring>{L"关闭"};
    }
    auto weak = std::weak_ptr<WSActionButton>(std::static_pointer_cast<WSActionButton>(shared_from_this()));
    WSOverlay::Result result = [weak](int i, const std::wstring& label)
    {
        if (auto self = weak.lock())
        {
            self->Publish({i < 0 ? L"cancel" : L"command", i, self->selected, label});
        }
    };
    auto presenter = WSButtonPresenter::Current();
    if (presenter && presenter(*this, entries, result))
    {
        return;
    }
    WSOverlay::Show(shared_from_this(), std::move(entries), std::move(result),
                    Get(L"title", modal ? text : L""), modal, Integer(L"popupwidth", modal ? 360 : 230));
}

void WSActionButton::Activate()
{
    if (!Flag(L"enabled", true) || (Command() && !Command()->Enabled()))
    {
        return;
    }
    if (tag == L"WSToggleButton")
    {
        checked_ = !Checked();
        props_[L"checked"] = checked_ ? L"true" : L"false";
        if (Command())
        {
            Command()->Check(checked_);
        }
        Publish({L"change", int(checked_), -1, checked_ ? L"true" : L"false"});
    }
    else if (tag == L"WSPopup" || tag == L"WSMenuBar" || tag == L"WSMessageBox" || tag == L"WSDialog" ||
             tag == L"WSPopover" || tag == L"WSTeachingTip")
    {
        Expand();
    }
    else if (tag == L"WSButtonGroup")
    {
        Choose(selected);
    }
    else
    {
        Publish({L"command", 0, -1, Get(L"command", text)});
    }
    Refresh();
}

void WSActionButton::Draw(NimCanvas& p)
{
    auto r = bounds_.Inset(1, 1);
    if (r.w <= 0 || r.h <= 0)
    {
        return;
    }
    const int radius = Integer(L"radius", theme.radius);
    if (tag == L"WSButtonGroup" || tag == L"WSMenuBar" || tag == L"WSRating")
    {
        const int n = tag == L"WSRating" ? std::clamp(Integer(L"max", 5), 1, 10) : int(items.size());
        for (int i = 0; i < n; ++i)
        {
            NimRect a{r.x + i * r.w / n, r.y, (i + 1) * r.w / n - i * r.w / n, r.h};
            if (tag == L"WSRating")
            {
                WSPainter::Icon(p, a.Inset(2, 2), L"star", i < selected ? theme.warning : theme.line, 1,
                                i < selected);
            }
            else
            {
                if (i == selected || a.Has(mouseX_, mouseY_))
                {
                    WSPainter::RoundRect(p, a.Inset(1, 0), radius, i == selected ? theme.tint : theme.panel);
                }
                Label(p, a, items[i], i == selected ? theme.accent : theme.ink, 1);
            }
        }
        return;
    }
    const auto appearance = Get(L"appearance");
    const bool solid = Checked() || appearance == L"primary" || appearance == L"danger";
    const uint32_t accent = appearance == L"danger" ? theme.error : theme.accent;
    const bool link = tag == L"WSHyperlink";
    uint32_t ink = link ? accent : solid ? 0xffffffff : theme.ink;
    if (!link)
    {
        auto c = solid ? accent : theme.surface;
        auto target = solid ? Mix(c, 0xffffffff, .14) : theme.tint;
        if (down_)
        {
            target = Mix(c, theme.ink, .15);
        }
        WSPainter::RoundRect(p, r, radius, solid ? c : over_ ? accent : theme.line);
        WSPainter::RoundRect(p, r.Inset(1, 1), std::max(0, radius - 1),
                             Mix(c, target, down_ ? 1 : hover_.Value()));
    }
    if (tag == L"WSSplitButton")
    {
        p.Fill({r.Right() - 32, r.y + 5, 1, r.h - 10}, solid ? 0x66ffffff : theme.line);
        WSPainter::Icon(p, {r.Right() - 24, r.y + r.h / 2 - 8, 16, 16}, L"chevron-down", ink);
        r.w -= 32;
    }
    auto icon = Get(L"icon");
    if (!icon.empty())
    {
        int size = std::min(18, r.h - 4);
        int x = text.empty() ? r.x + (r.w - size) / 2
                             : r.x + std::max(6, (r.w - size - 8 - p.Width(text, theme.font)) / 2);
        WSPainter::Icon(p, {x, r.y + (r.h - size) / 2, size, size}, icon, ink);
        r.x += size + 8;
        r.w -= size + 8;
    }
    Label(p, r, text, ink, 1, solid);
    if (link && over_)
    {
        int w = std::min(r.w, p.Width(text, theme.font));
        p.Fill({r.x + (r.w - w) / 2, r.y + r.h / 2 + theme.font / 2 + 2, w, 1}, ink);
    }
}

bool WSActionButton::Handle(const WSInput& e)
{
    const bool inside = bounds_.Has(e.x, e.y);
    if (e.type == WSType::Move || e.type == WSType::Leave)
    {
        bool next = e.type == WSType::Move && inside;
        if (over_ != next)
        {
            hover_.Start(hover_.Value(), next ? 1 : 0, theme.animation);
            over_ = next;
        }
        return true;
    }
    if (e.type == WSType::Blur || e.type == WSType::Cancel)
    {
        down_ = false;
        return false;
    }
    if (e.Click())
    {
        down_ = true;
        return true;
    }
    if (e.type == WSType::Release)
    {
        if (!down_ || !inside)
        {
            down_ = false;
            return false;
        }
        down_ = false;
        if (tag == L"WSSplitButton" && e.x >= bounds_.Right() - 33)
        {
            Expand();
            return true;
        }
        if (tag == L"WSRating")
        {
            selected = 1 + (e.x - bounds_.x) * std::clamp(Integer(L"max", 5), 1, 10) / std::max(1, bounds_.w);
            props_[L"value"] = std::to_wstring(selected);
            Emit(L"change", selected, props_[L"value"]);
            return true;
        }
        if ((tag == L"WSButtonGroup" || tag == L"WSMenuBar") && !items.empty())
        {
            selected = (e.x - bounds_.x) * int(items.size()) / std::max(1, bounds_.w);
        }
        Activate();
        return true;
    }
    if (e.key == WSKey::Enter || e.key == WSKey::Space)
    {
        Activate();
        return true;
    }
    if (e.key == WSKey::Down && tag == L"WSSplitButton")
    {
        Expand();
        return true;
    }
    return false;
}
