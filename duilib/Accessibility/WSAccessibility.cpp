#include "WSAccessibleAdapter.h"
#include "duilib/Widgets/WSMetadata.h"
#include <limits>

class WSAccessibilityTree::Impl
{
  public:
    struct Entry
    {
        WSAccessibleNode node;
        std::weak_ptr<WSWidget> widget;
        std::function<void()> focus;
        std::function<bool(WSAccessibleAction, const std::wstring&)> native;
        std::vector<uint64_t> children;
        bool managed = false;
    };
    struct Frame
    {
        std::map<uint64_t, Entry> entries;
        std::map<const WSWidget*, uint64_t> ids;
        std::map<uintptr_t, uint64_t> nativeIds;
        std::map<std::wstring, std::pair<std::wstring, uint64_t>> labels;
        std::vector<uint64_t> order;
        uint64_t focused = 0;
        void Insert(Entry entry)
        {
            auto id = entry.node.id;
            if (entry.node.parent)
            {
                auto parent = entries.find(entry.node.parent);
                if (parent == entries.end())
                {
                    return;
                }
                parent->second.children.push_back(id);
                entry.node.depth = parent->second.node.depth + 1;
                entry.node.state.enabled = entry.node.state.enabled && parent->second.node.state.enabled;
            }
            if (entry.node.state.focused)
            {
                focused = id;
            }
            if (!entry.node.automationId.empty() && !entry.node.state.password)
            {
                labels[entry.node.automationId] = {entry.node.name, id};
            }
            order.push_back(id);
            entries.emplace(id, std::move(entry));
        }
    };
    Frame current, pending;
    WSAccessibleProvider* provider = nullptr;
    uintptr_t window = 0;
    double scale = 1;
    NimRect origin;
    uint32_t serial = 1;
    bool alive = true;
    uint64_t target = 0;
    static uint64_t Base(uint64_t id)
    {
        return id & 0xffffffff00000000ULL;
    }
    const Entry* Get(uint64_t id) const
    {
        auto it = current.entries.find(Base(id));
        if (!alive || it == current.entries.end() || (it->second.managed && it->second.widget.expired()))
        {
            return nullptr;
        }
        return &it->second;
    }
};

class WSAccessibleWindows final
{
  public:
    static std::map<uintptr_t, std::shared_ptr<WSAccessibilityTree>>& All()
    {
        static thread_local std::map<uintptr_t, std::shared_ptr<WSAccessibilityTree>> trees;
        return trees;
    }
};

WSAccessibilityTree::WSAccessibilityTree(uintptr_t window) : impl_(std::make_unique<Impl>())
{
    impl_->window = window;
}

WSAccessibilityTree::~WSAccessibilityTree() = default;
uintptr_t WSAccessibilityTree::Window() const
{
    return impl_->window;
}

uint64_t WSAccessibilityTree::Find(const WSWidget& item) const
{
    auto it = impl_->current.ids.find(&item);
    return it == impl_->current.ids.end() ? 0 : it->second;
}

std::shared_ptr<WSWidget> WSAccessibilityTree::Widget(uint64_t id) const
{
    auto* entry = impl_->Get(id);
    return entry ? entry->widget.lock() : nullptr;
}

// 系统查询使用屏幕物理坐标，编辑器内部继续使用逻辑坐标与原有行索引。
std::vector<NimRect> WSAccessibilityTree::TextBounds(uint64_t id, int first, int last) const
{
    auto n = Node(id);
    if (!n.id || n.state.password || n.state.offscreen)
    {
        return {};
    }
    auto w = Widget(id);
    if (!w || n.role != WSAccessibleRole::Edit)
    {
        return {n.bounds};
    }
    auto boxes = WSAccessibleAdapter::TextBounds(*w, first, last);
    for (auto& box : boxes)
    {
        box = WSAccessibleAdapter::Screen(box, impl_->scale, impl_->origin);
    }
    return boxes;
}

int WSAccessibilityTree::TextOffset(uint64_t id, int x, int y) const
{
    auto n = Node(id);
    auto w = Widget(id);
    if (!w || n.state.password || n.role != WSAccessibleRole::Edit)
    {
        return int(n.caret);
    }
    return WSAccessibleAdapter::TextOffset(*w, int(std::floor((x - impl_->origin.x + .5) / impl_->scale)),
                                           int(std::floor((y - impl_->origin.y + .5) / impl_->scale)));
}

std::pair<int, int> WSAccessibilityTree::VisibleText(uint64_t id) const
{
    auto n = Node(id);
    const auto& r = n.bounds;
    return {TextOffset(id, r.x, r.y), TextOffset(id, r.Right() - 1, r.Bottom() - 1)};
}

WSAccessibleNode WSAccessibilityTree::Node(uint64_t id) const
{
    auto* entry = impl_->Get(id);
    if (!entry)
    {
        return {};
    }
    auto part = uint32_t(id);
    if (!part)
    {
        return entry->node;
    }
    auto widget = entry->widget.lock();
    if (!widget || part > WSAccessibleAdapter::ChildCount(entry->node))
    {
        return {};
    }
    auto node = WSAccessibleAdapter::Virtual(*widget, entry->node, part, impl_->scale, impl_->origin);
    if (impl_->target == id)
    {
        node.state.focused = entry->node.state.focused;
    }
    return node;
}

size_t WSAccessibilityTree::Count(uint64_t parent) const
{
    auto* entry = impl_->Get(parent);
    return entry && !uint32_t(parent) ? entry->children.size() + WSAccessibleAdapter::ChildCount(entry->node)
                                      : 0;
}

uint64_t WSAccessibilityTree::Child(uint64_t parent, size_t index) const
{
    auto* entry = impl_->Get(parent);
    if (!entry || index >= Count(parent))
    {
        return 0;
    }
    if (index < entry->children.size())
    {
        return entry->children[index];
    }
    return parent + index - entry->children.size() + 1;
}

int WSAccessibilityTree::Index(uint64_t id) const
{
    auto* entry = impl_->Get(id);
    if (!entry)
    {
        return -1;
    }
    if (uint32_t(id))
    {
        return int(entry->children.size() + uint32_t(id) - 1);
    }
    auto* parent = impl_->Get(entry->node.parent);
    if (!parent)
    {
        return -1;
    }
    auto& list = parent->children;
    return int(std::find(list.begin(), list.end(), id) - list.begin());
}

uint64_t WSAccessibilityTree::Focused() const
{
    if (impl_->target && Impl::Base(impl_->target) == impl_->current.focused && Node(impl_->target).id)
    {
        return impl_->target;
    }
    return impl_->current.focused;
}

uint64_t WSAccessibilityTree::Hit(int x, int y) const
{
    for (auto it = impl_->current.order.rbegin(); it != impl_->current.order.rend(); ++it)
    {
        auto* entry = impl_->Get(*it);
        if (!entry || !entry->node.bounds.Has(x, y))
        {
            continue;
        }
        if (auto w = entry->widget.lock())
        {
            auto part = WSAccessibleAdapter::Hit(*w, int(std::floor((x - impl_->origin.x + .5) / impl_->scale)),
                                                 int(std::floor((y - impl_->origin.y + .5) / impl_->scale)));
            if (part && Node(*it + part).id)
            {
                return *it + part;
            }
        }
        return *it;
    }
    return 0;
}

std::vector<WSAccessibleNode> WSAccessibilityTree::Snapshot() const
{
    std::vector<WSAccessibleNode> result;
    for (auto id : impl_->current.order)
    {
        auto node = Node(id);
        if (node.id)
        {
            result.push_back(std::move(node));
        }
    }
    return result;
}

bool WSAccessibilityTree::Perform(uint64_t id, WSAccessibleAction action, const std::wstring& value, int first,
                                  int last)
{
    auto node = Node(id);
    auto* entry = impl_->Get(id);
    if (!entry || !node.id || !node.state.enabled)
    {
        return false;
    }
    auto native = entry->native;
    if (native)
    {
        return native(action, value);
    }
    auto w = entry->widget.lock();
    if (!w)
    {
        return false;
    }
    auto focus = entry->focus;
    if (action == WSAccessibleAction::Focus)
    {
        if (!node.state.focusable || !focus)
        {
            return false;
        }
        impl_->target = id;
        if (uint32_t(id))
        {
            WSAccessibleAdapter::Apply(*w, node, WSAccessibleAction::Focus, {}, 0, 0);
        }
        focus();
        return true;
    }
    return WSAccessibleAdapter::Apply(*w, node, action, value, first, last);
}

bool WSAccessibility::Enabled()
{
#ifdef NIM_ENABLE_ACCESSIBILITY
    return true;
#else
    return false;
#endif
}

std::shared_ptr<WSAccessibilityTree> WSAccessibility::Tree(uintptr_t window)
{
    auto& windows = WSAccessibleWindows::All();
    auto it = windows.find(window);
    return it == windows.end() ? nullptr : it->second;
}

std::vector<uintptr_t> WSAccessibility::Windows()
{
    std::vector<uintptr_t> ids;
    for (const auto& pair : WSAccessibleWindows::All())
    {
        ids.push_back(pair.first);
    }
    return ids;
}

void WSAccessibility::Destroy(uintptr_t window)
{
    auto tree = Tree(window);
    if (!tree)
    {
        return;
    }
    auto& data = *tree->impl_;
    data.alive = false;
    if (data.provider)
    {
        data.provider->Remove(window);
    }
    data.current = {};
    data.pending = {};
    data.provider = nullptr;
    WSAccessibleWindows::All().erase(window);
}

void WSAccessibility::Begin(uintptr_t window, NimRect bounds, const std::wstring& title, double scale,
                            WSAccessibleProvider* provider)
{
    if (!Enabled() || !window)
    {
        return;
    }
    auto& tree = WSAccessibleWindows::All()[window];
    if (!tree)
    {
        tree = std::make_shared<WSAccessibilityTree>(window);
    }
    auto& data = *tree->impl_;
    data.pending = {};
    data.provider = provider;
    data.scale = scale > 0 ? scale : 1;
    data.origin = bounds;
    WSAccessibilityTree::Impl::Entry root;
    root.node.id = WSAccessibilityTree::Root;
    root.node.role = WSAccessibleRole::Window;
    root.node.bounds = bounds;
    root.node.name = title;
    data.pending.Insert(std::move(root));
}

bool WSAccessibility::Hidden(const WSWidget& w)
{
    auto value = w.Get(L"accessibleHidden"), visible = w.Get(L"visible");
    return value == L"true" || value == L"1" || visible == L"false" || visible == L"0";
}

uint64_t WSAccessibility::Add(uintptr_t window, const std::shared_ptr<WSWidget>& w, uint64_t parent,
                              std::function<void()> focus, bool enabled)
{
    auto tree = Tree(window);
    if (!tree || !w || Hidden(*w))
    {
        return 0;
    }
    auto& data = *tree->impl_;
    if (data.pending.ids.count(w.get()))
    {
        return data.pending.ids.at(w.get());
    }
    auto id = tree->Find(*w);
    if (!id || tree->Widget(id) != w)
    {
        id = uint64_t(++data.serial) << 32;
    }
    WSAccessibilityTree::Impl::Entry record;
    record.managed = true;
    record.widget = w;
    record.focus = std::move(focus);
    record.node = WSAccessibleAdapter::Describe(*w);
    record.node.id = id;
    record.node.parent = parent ? parent : WSAccessibilityTree::Root;
    record.node.bounds = WSAccessibleAdapter::Screen(w->Bounds(), data.scale, data.origin);
    record.node.state.enabled &= enabled;
    data.pending.ids[w.get()] = id;
    data.pending.Insert(std::move(record));
    return id;
}

uint64_t WSAccessibility::Native(uintptr_t window, uintptr_t key, WSAccessibleNode node,
                                 std::function<bool(WSAccessibleAction, const std::wstring&)> apply)
{
    auto tree = Tree(window);
    if (!tree)
    {
        return 0;
    }
    auto& data = *tree->impl_;
    auto it = data.current.nativeIds.find(key);
    auto id = it == data.current.nativeIds.end() ? uint64_t(++data.serial) << 32 : it->second;
    node.id = id;
    if (!node.parent)
    {
        node.parent = WSAccessibilityTree::Root;
    }
    WSAccessibilityTree::Impl::Entry entry;
    entry.node = std::move(node);
    entry.native = std::move(apply);
    data.pending.nativeIds[key] = id;
    data.pending.Insert(std::move(entry));
    return id;
}

void WSAccessibility::Label(uintptr_t window, const std::wstring& name, const std::wstring& text)
{
    if (auto tree = Tree(window); tree && !name.empty())
    {
        tree->impl_->pending.labels[name] = {text, 0};
    }
}

// 先发布完整帧，再发通知。读屏工具在通知中回查时能拿到一致的父子关系。
void WSAccessibility::End(uintptr_t window)
{
    auto tree = Tree(window);
    if (!tree)
    {
        return;
    }
    auto& data = *tree->impl_;
    auto before = std::move(data.current);
    data.current = std::move(data.pending);
    auto& now = data.current;
    bool changed = before.order != now.order;
    for (auto& pair : now.entries)
    {
        auto& n = pair.second.node;
        auto w = pair.second.widget.lock();
        if (w)
        {
            auto label = now.labels.find(w->Get(L"accessibleLabelledBy"));
            if (label != now.labels.end())
            {
                n.labelledBy = label->second.second;
                if (w->Get(L"accessibleName").empty() && !label->second.first.empty())
                {
                    n.name = label->second.first;
                }
            }
        }
    }
    auto* provider = data.provider;
    if (!provider)
    {
        return;
    }
    for (auto& pair : now.entries)
    {
        auto it = before.entries.find(pair.first);
        if (it == before.entries.end())
        {
            continue;
        }
        auto& a = it->second.node;
        auto& b = pair.second.node;
        changed |= a.parent != b.parent || a.rows != b.rows || a.columns != b.columns;
        if (a.name != b.name)
        {
            provider->Notify(window, WSAccessibleEvent::Name, a, b);
        }
        if (a.value != b.value || a.current != b.current)
        {
            provider->Notify(
                window, b.role == WSAccessibleRole::Edit ? WSAccessibleEvent::Text : WSAccessibleEvent::Value,
                a, b);
        }
        if (a.state.checked != b.state.checked || a.state.enabled != b.state.enabled ||
            a.state.expanded != b.state.expanded)
        {
            provider->Notify(window, WSAccessibleEvent::State, a, b);
        }
        if (a.row != b.row || a.column != b.column || a.caret != b.caret || a.anchor != b.anchor)
        {
            provider->Notify(window, WSAccessibleEvent::Selection, a, b);
        }
        if (a.bounds.x != b.bounds.x || a.bounds.y != b.bounds.y || a.bounds.w != b.bounds.w ||
            a.bounds.h != b.bounds.h)
        {
            provider->Notify(window, WSAccessibleEvent::Bounds, a, b);
        }
    }
    if (changed)
    {
        provider->Notify(window, WSAccessibleEvent::Structure, {}, tree->Node(WSAccessibilityTree::Root));
    }
    if (before.focused != now.focused)
    {
        WSAccessibleNode previous;
        auto old = before.entries.find(before.focused);
        if (old != before.entries.end())
        {
            previous = old->second.node;
        }
        provider->Notify(window, WSAccessibleEvent::Focus, previous, tree->Node(tree->Focused()));
    }
}
