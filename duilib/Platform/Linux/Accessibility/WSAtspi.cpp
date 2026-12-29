#ifdef NIM_ENABLE_ACCESSIBILITY
#include "WSAccessibleLinux.h"
#include "core/NimVersion.h"
#include <charconv>
#include <sstream>
#include <iomanip>
#include <cwctype>

using WSRole = WSAccessibleRole;
using WSAct = WSAccessibleAction;

class WSAtspiValue final
{
  public:
    static GVariant* Text(const std::wstring& text)
    {
        return g_variant_new_string(NimResources::Utf8(text).c_str());
    }
    static GVariant* Tuple(GVariant* item)
    {
        return g_variant_new_tuple(&item, 1);
    }
    static GVariant* InterfaceList(const std::vector<std::string>& interfaces)
    {
        GVariantBuilder builder;
        g_variant_builder_init(&builder, G_VARIANT_TYPE("as"));
        for (const auto& name : interfaces)
        {
            g_variant_builder_add(&builder, "s", name.c_str());
        }
        return g_variant_builder_end(&builder);
    }
};

std::string WSAccessibleLinux::Path(uintptr_t window, uint64_t id)
{
    if (!window)
    {
        return "/org/a11y/atspi/accessible/root";
    }
    return "/org/a11y/atspi/accessible/w" + std::to_string(window) + "_" + std::to_string(id);
}

WSAccessibleLinux::Target WSAccessibleLinux::Resolve(const char* path)
{
    Target target;
    if (!path)
    {
        return target;
    }
    std::string_view key = path;
    key.remove_prefix(key.rfind('/') + 1);
    if (key == "root")
    {
        target.application = true;
        target.node.name = L"NIM";
        auto windows = WSAccessibility::Windows();
        if (!windows.empty())
        {
            target.node.name = WSAccessibility::Tree(windows.front())->Node(WSAccessibilityTree::Root).name;
        }
        return target;
    }
    if (key.size() < 4 || key.front() != 'w')
    {
        return target;
    }
    uintptr_t window = 0;
    uint64_t id = 0;
    auto end = key.data() + key.size();
    auto first = std::from_chars(key.data() + 1, end, window);
    if (first.ec != std::errc{} || first.ptr == end || *first.ptr != '_')
    {
        return target;
    }
    auto second = std::from_chars(first.ptr + 1, end, id);
    if (second.ec != std::errc{} || second.ptr != end)
    {
        return target;
    }
    target.tree = WSAccessibility::Tree(window);
    if (target.tree)
    {
        target.node = target.tree->Node(id);
    }
    return target;
}

std::vector<std::pair<const char*, WSAct>> WSAccessibleLinux::Actions(const Target& t)
{
    std::vector<std::pair<const char*, WSAct>> actions;
    auto& n = t.node;
    if (n.role == WSRole::Button)
    {
        actions.emplace_back("click", WSAct::Invoke);
    }
    if (n.role == WSRole::Switch)
    {
        actions.emplace_back("toggle", WSAct::Toggle);
    }
    if (n.role == WSRole::Slider || n.role == WSRole::Spin)
    {
        actions.emplace_back("increment", WSAct::Increase);
        actions.emplace_back("decrement", WSAct::Decrease);
    }
    if (n.role == WSRole::Item || n.role == WSRole::Cell)
    {
        actions.emplace_back("select", WSAct::Select);
    }
    if (n.state.expandable)
    {
        actions.emplace_back(n.state.expanded ? "collapse" : "expand",
                             n.state.expanded ? WSAct::Collapse : WSAct::Expand);
    }
    return actions;
}

std::vector<std::string> WSAccessibleLinux::Names(const Target& t)
{
    std::vector<std::string> names{"Accessible"};
    if (t.application)
    {
        names.emplace_back("Application");
    }
    else
    {
        names.emplace_back("Component");
        auto r = t.node.role;
        if (!Actions(t).empty())
        {
            names.emplace_back("Action");
        }
        if (r == WSRole::Slider || r == WSRole::Spin || r == WSRole::Progress)
        {
            names.emplace_back("Value");
        }
        if (r == WSRole::Table || r == WSRole::Tree)
        {
            names.emplace_back("Table");
        }
        if (r == WSRole::Cell)
        {
            names.emplace_back("TableCell");
        }
        if (r == WSRole::List || r == WSRole::Tab || r == WSRole::Table || r == WSRole::Tree)
        {
            names.emplace_back("Selection");
        }
        if (!t.node.state.password &&
            (r == WSRole::Edit || r == WSRole::Cell || r == WSRole::Text || r == WSRole::Chart))
        {
            names.emplace_back("Text");
            if (!t.node.state.readOnly && (r == WSRole::Edit || r == WSRole::Cell))
            {
                names.emplace_back("EditableText");
            }
        }
    }
    for (auto& name : names)
    {
        name = "org.a11y.atspi." + name;
    }
    return names;
}

GDBusInterfaceInfo** WSAccessibleLinux::Interfaces(const char* child)
{
    auto target = Resolve(child);
    if (!target.application && !target.node.id)
    {
        return nullptr;
    }
    auto names = Names(target);
    auto output = g_new0(GDBusInterfaceInfo*, names.size() + 1);
    size_t i = 0;
    for (const auto& name : names)
    {
        auto* descriptor = g_dbus_node_info_lookup_interface(schema_, name.c_str());
        if (descriptor)
        {
            output[i++] = g_dbus_interface_info_ref(descriptor);
        }
    }
    return output;
}

uint32_t WSAccessibleLinux::Role(const Target& t)
{
    // 与 AT-SPI2 的 AtspiRole 枚举对应，不向插件公开系统枚举。
    static constexpr uint32_t codes[] = {23, 39, 43, 7, 51, 52, 29, 79, 55, 66, 56, 80, 42, 31, 38, 32};
    if (t.application)
    {
        return 75;
    }
    return t.node.state.password ? 40 : codes[size_t(t.node.role)];
}

GVariant* WSAccessibleLinux::States(const Target& t)
{
    auto& s = t.node.state;
    guint32 bits[2]{};
    auto set = [&](unsigned index, bool value)
    {
        if (value)
        {
            bits[index / 32] |= 1u << (index % 32);
        }
    };
    set(4, s.checked);
    set(7, !s.readOnly && t.node.role == WSRole::Edit);
    set(8, s.enabled);
    set(9, s.expandable);
    set(10, s.expanded);
    set(11, s.focusable);
    set(12, s.focused);
    set(17, s.multiline);
    set(22, t.node.role == WSRole::Cell || t.node.role == WSRole::Item);
    set(23, s.selected);
    set(24, s.enabled);
    set(25, !s.offscreen);
    set(30, true);
    set(43, s.readOnly);
    return g_variant_new_fixed_array(G_VARIANT_TYPE_UINT32, bits, 2, sizeof(guint32));
}

GVariant* WSAccessibleLinux::Ref(uintptr_t window, uint64_t id) const
{
    if (window && !id)
    {
        return g_variant_new("(so)", "", "/org/a11y/atspi/null");
    }
    return g_variant_new("(so)", busName_.c_str(), Path(window, id).c_str());
}

GVariant* WSAccessibleLinux::Parent(const Target& t) const
{
    if (t.application)
    {
        return g_variant_new("(so)", desktopBus_.c_str(), desktopPath_.c_str());
    }
    return t.node.parent ? Ref(t.tree->Window(), t.node.parent) : Ref(0, 0);
}

GVariant* WSAccessibleLinux::Children(const Target& t) const
{
    GVariantBuilder list;
    g_variant_builder_init(&list, G_VARIANT_TYPE("a(so)"));
    if (t.application)
    {
        for (auto id : WSAccessibility::Windows())
        {
            g_variant_builder_add_value(&list, Ref(id, WSAccessibilityTree::Root));
        }
    }
    else
    {
        // 很大的表格由表格接口或单个索引读取，避免一次性构造不可传输的消息。
        auto count = std::min<size_t>(t.tree->Count(t.node.id), 4096);
        for (size_t i = 0; i < count; ++i)
        {
            g_variant_builder_add_value(&list, Ref(t.tree->Window(), t.tree->Child(t.node.id, i)));
        }
    }
    return WSAtspiValue::Tuple(g_variant_builder_end(&list));
}

GVariant* WSAccessibleLinux::Cache()
{
    GVariantBuilder array;
    g_variant_builder_init(&array, G_VARIANT_TYPE("a((so)(so)(so)iiassusau)"));
    auto append = [&](const Target& target, int index, int children)
    {
        const auto& n = target.node;
        auto id = target.application ? 0 : target.tree->Window();
        g_variant_builder_add(&array, "(@(so)@(so)@(so)ii@assus@au)", Ref(id, n.id), Ref(0, 0), Parent(target),
                              index, children, WSAtspiValue::InterfaceList(Names(target)),
                              NimResources::Utf8(n.name).c_str(), Role(target),
                              NimResources::Utf8(n.description).c_str(), States(target));
    };
    auto windows = WSAccessibility::Windows();
    append(Resolve("root"), -1, int(windows.size()));
    int i = 0;
    for (auto id : windows)
    {
        auto tree = WSAccessibility::Tree(id);
        for (const auto& n : tree->Snapshot())
        {
            append({tree, n, false}, n.parent ? tree->Index(n.id) : i, int(tree->Count(n.id)));
        }
        ++i;
    }
    return WSAtspiValue::Tuple(g_variant_builder_end(&array));
}

GVariant* WSAccessibleLinux::Read(const Target& t, const char*, const char* key)
{
    std::string_view k = key;
    if (k == "version" || k == "InterfaceVersion")
    {
        return g_variant_new_uint32(1);
    }
    const auto& n = t.node;
    if (!t.application && !n.id)
    {
        return nullptr;
    }
    if (k == "Name")
    {
        return WSAtspiValue::Text(n.name);
    }
    if (k == "Description" || k == "HelpText")
    {
        return WSAtspiValue::Text(n.description);
    }
    if (k == "AccessibleId")
    {
        return WSAtspiValue::Text(n.automationId);
    }
    if (k == "Locale")
    {
        return g_variant_new_string(g_get_language_names()[0]);
    }
    if (k == "Parent")
    {
        return Parent(t);
    }
    if (k == "ChildCount")
    {
        return g_variant_new_int32(
            int(t.application ? WSAccessibility::Windows().size() : t.tree->Count(n.id)));
    }
    if (k == "Id")
    {
        return g_variant_new_int32(applicationId_);
    }
    if (k == "ToolkitName")
    {
        return g_variant_new_string("NIM");
    }
    if (k == "Version" || k == "ToolkitVersion")
    {
        return g_variant_new_string(NIM_VERSION_STRING);
    }
    if (k == "AtspiVersion")
    {
        return g_variant_new_string("2.0");
    }
    if (k == "NActions")
    {
        return g_variant_new_int32(int(Actions(t).size()));
    }
    if (k == "CurrentValue")
    {
        return g_variant_new_double(n.current);
    }
    if (k == "MinimumValue")
    {
        return g_variant_new_double(n.minimum);
    }
    if (k == "MaximumValue")
    {
        return g_variant_new_double(n.maximum);
    }
    if (k == "MinimumIncrement")
    {
        return g_variant_new_double(n.step);
    }
    if (k == "Text")
    {
        return WSAtspiValue::Text(n.value + n.unit);
    }
    if (k == "CharacterCount")
    {
        return g_variant_new_int32(int(n.role == WSRole::Text ? n.name.size() : n.value.size()));
    }
    if (k == "CaretOffset")
    {
        return g_variant_new_int32(int(n.caret));
    }
    if (k == "NRows")
    {
        return g_variant_new_int32(n.rows);
    }
    if (k == "NColumns")
    {
        return g_variant_new_int32(n.columns);
    }
    if (k == "NSelectedRows" || k == "NSelectedChildren")
    {
        return g_variant_new_int32(n.row >= 0 ? 1 : 0);
    }
    if (k == "NSelectedColumns")
    {
        return g_variant_new_int32(n.column >= 0 && n.row >= 0 ? 1 : 0);
    }
    if (k == "ColumnSpan" || k == "RowSpan")
    {
        return g_variant_new_int32(1);
    }
    if (k == "Position")
    {
        return g_variant_new("(ii)", n.row, n.column);
    }
    if (k == "Table")
    {
        return Parent(t);
    }
    if (k == "Caption" || k == "Summary")
    {
        return Ref(1, 0);
    }
    return nullptr;
}

bool WSAccessibleLinux::Write(const Target& t, const char*, const char* key, GVariant* value)
{
    if (t.application && std::string_view(key) == "Id")
    {
        applicationId_ = g_variant_get_int32(value);
        return true;
    }
    if (t.tree && t.node.id && std::string_view(key) == "CurrentValue")
    {
        std::wostringstream text;
        text.imbue(std::locale::classic());
        text << std::setprecision(17) << g_variant_get_double(value);
        return t.tree->Perform(t.node.id, WSAct::SetValue, text.str());
    }
    return false;
}

#endif
