#include "WSEvent.h"
#include "WSMetadata.h"

class WSFocusState final
{
  public:
    static std::map<uintptr_t, std::weak_ptr<WSWidget>>& Windows()
    {
        static thread_local std::map<uintptr_t, std::weak_ptr<WSWidget>> entries;
        return entries;
    }
};

bool WSWidget::TabStop() const
{
    auto info = WSMetadata::Find(tag);
    return Flag(L"visible", true) && Flag(L"enabled", true) && (!command_ || command_->Enabled()) &&
           Flag(L"tabstop", !info || info->tabStop);
}

void WSWidget::SetEventParent(const std::shared_ptr<WSWidget>& parent)
{
    if (parent_.lock() == parent)
    {
        return;
    }
    for (auto node = parent; node; node = node->parent_.lock())
    {
        if (node.get() == this)
        {
            return;
        }
    }
    parent_ = parent;
}

std::shared_ptr<WSWidget> WSWidget::EventParent() const
{
    return parent_.lock();
}

WSConnection WSWidget::OnEvent(const std::wstring& action, EventHandler handler, bool capture)
{
    auto weak = weak_from_this();
    if (weak.expired() || !handler || action.empty())
    {
        return {};
    }
    auto id = ++serial_;
    routes_[id] = {action, std::move(handler), capture};
    return WSConnection(
        [weak, id]
        {
            if (auto node = weak.lock())
            {
                node->routes_.erase(id);
            }
        });
}

bool WSWidget::HasRoutes() const
{
    if (!routes_.empty())
    {
        return true;
    }
    for (auto current = parent_.lock(); current; current = current->parent_.lock())
    {
        if (!current->routes_.empty())
        {
            return true;
        }
    }
    return false;
}

void WSWidget::Dispatch(WSEvent& event, bool capture)
{
    if (routes_.empty())
    {
        return;
    }
    event.current = this;
    const auto limit = serial_;
    size_t previous = 0;
    while (!event.stopped)
    {
        auto it = routes_.upper_bound(previous);
        if (it == routes_.end() || it->first > limit)
        {
            break;
        }
        previous = it->first;
        const auto& slot = it->second;
        if (capture == slot.capture && (slot.action == event.action || slot.action == L"*"))
        {
            auto callback = slot.handler;
            callback(event);
        }
    }
}

// 固定本次事件经过的父节点。回调切页或重新挂接时，当前路径不会跳到新页面。
bool WSWidget::Route(WSEvent& event, const std::function<void()>& target)
{
    std::vector<std::shared_ptr<WSWidget>> path;
    for (auto node = parent_.lock(); node; node = node->parent_.lock())
    {
        path.push_back(node);
    }
    event.phase = WSEvent::Phase::Capture;
    for (auto i = path.rbegin(); i != path.rend() && !event.stopped; ++i)
    {
        (*i)->Dispatch(event, true);
    }
    event.phase = WSEvent::Phase::Target;
    if (!event.stopped)
    {
        Dispatch(event, true);
    }
    if (!event.prevented)
    {
        target();
    }
    if (!event.stopped)
    {
        Dispatch(event, false);
    }
    event.phase = WSEvent::Phase::Bubble;
    for (auto& node : path)
    {
        if (event.stopped)
        {
            break;
        }
        node->Dispatch(event, false);
    }
    return event.handled;
}

bool WSWidget::HandleInput(const WSInput& input)
{
    if (!HasRoutes())
    {
        return Handle(input);
    }
    static const std::wstring names[] = {L"pointer.press",
                                         L"pointer.double",
                                         L"pointer.context",
                                         L"pointer.move",
                                         L"pointer.release",
                                         L"pointer.wheel",
                                         L"key",
                                         L"pointer.cancel",
                                         L"blur",
                                         L"pointer.leave",
                                         L"drop",
                                         L"pointer.middle",
                                         L"pointer.right"};
    auto index = static_cast<size_t>(input.type);
    if (index >= std::size(names))
    {
        return false;
    }
    WSEvent event{names[index], *this, &input};
    return Route(event,
                 [&]
                 {
                     event.handled = Handle(input) || event.handled;
                 });
}

std::shared_ptr<WSWidget> WSWidget::Focused(uintptr_t window)
{
    auto& entries = WSFocusState::Windows();
    auto it = entries.find(window);
    if (it == entries.end())
    {
        return {};
    }
    auto node = it->second.lock();
    if (!node || node->window != window)
    {
        entries.erase(it);
        return {};
    }
    return node;
}

void WSWidget::ClearFocus(uintptr_t window)
{
    WSFocusState::Windows().erase(window);
}

void WSWidget::SetFocused(bool focused)
{
    auto self = weak_from_this().lock();
    if (!self)
    {
        return;
    }
    auto old = Focused(window);
    if (!focused)
    {
        if (old == self)
        {
            ClearFocus(window);
        }
        Input({WSInput::Type::Blur});
        return;
    }
    if (old == self)
    {
        return;
    }
    WSFocusState::Windows()[window] = self;
    if (old)
    {
        old->Input({WSInput::Type::Blur});
    }
    if (Focused(window) == self && HasRoutes())
    {
        static const std::wstring focus = L"focus";
        WSEvent event{focus, *this};
        Route(event,
              []()
              {
              });
    }
}
