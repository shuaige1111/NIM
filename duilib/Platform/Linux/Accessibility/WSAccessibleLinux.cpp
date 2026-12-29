#ifdef NIM_ENABLE_ACCESSIBILITY
#include "WSAccessibleLinux.h"
#include "duilib/Accessibility/WSAccessibleAdapter.h"
#include "duilib/Widgets/WSOverlay.h"
#include "core/NimLog.h"
#include <cstdlib>
#include <cstring>

class WSBusMethods final
{
  public:
    static GDBusInterfaceInfo** Introspect(GDBusConnection*, const gchar*, const gchar*, const gchar* child,
                                           gpointer data)
    {
        return static_cast<WSAccessibleLinux*>(data)->Interfaces(child);
    }
    static gchar** Enumerate(GDBusConnection*, const gchar*, const gchar*, gpointer)
    {
        auto list = g_new0(gchar*, 2);
        list[0] = g_strdup("root");
        return list;
    }
    static const GDBusInterfaceVTable* Dispatch(GDBusConnection*, const gchar*, const gchar*, const gchar*,
                                                const gchar*, gpointer* output, gpointer data)
    {
        *output = data;
        return Table();
    }
    static const GDBusInterfaceVTable* Table()
    {
        static const GDBusInterfaceVTable methods{Invoke, Read, Write};
        return &methods;
    }
    static void Invoke(GDBusConnection*, const gchar*, const gchar* path, const gchar* iface,
                       const gchar* method, GVariant* args, GDBusMethodInvocation* invocation, gpointer data)
    {
        try
        {
            auto* service = static_cast<WSAccessibleLinux*>(data);
            auto target = service->Resolve(path);
            if (auto* reply = service->Call(target, iface, method, args))
            {
                g_dbus_method_invocation_return_value(invocation, reply);
                return;
            }
        }
        catch (...)
        {
            NimLog::Warn("a11y.method.failed");
        }
        g_dbus_method_invocation_return_error_literal(invocation, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS,
                                                      "Unknown accessible or invalid operation");
    }
    static GVariant* Read(GDBusConnection*, const gchar*, const gchar* path, const gchar* iface,
                          const gchar* key, GError** error, gpointer data)
    {
        try
        {
            auto* service = static_cast<WSAccessibleLinux*>(data);
            if (auto* reply = service->Read(service->Resolve(path), iface, key))
            {
                return reply;
            }
        }
        catch (...)
        {
        }
        g_set_error_literal(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY, "Invalid property");
        return nullptr;
    }
    static gboolean Write(GDBusConnection*, const gchar*, const gchar* path, const gchar* iface,
                          const gchar* key, GVariant* value, GError** error, gpointer data)
    {
        try
        {
            auto* service = static_cast<WSAccessibleLinux*>(data);
            if (service->Write(service->Resolve(path), iface, key, value))
            {
                return TRUE;
            }
        }
        catch (...)
        {
        }
        g_set_error_literal(error, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS, "Invalid value");
        return FALSE;
    }
};

std::shared_ptr<WSAccessibleLinux> WSAccessibleLinux::Attach(NimDispatcher& loop)
{
    static thread_local std::weak_ptr<WSAccessibleLinux> shared;
    if (auto active = shared.lock())
    {
        return active;
    }
    auto service = std::make_shared<WSAccessibleLinux>(loop);
    shared = service;
    service->Pump();
    return service;
}

WSAccessibleLinux::WSAccessibleLinux(NimDispatcher& loop) : loop_(loop)
{
    context_ = g_main_context_new();
    const char* disabled = std::getenv("NO_AT_BRIDGE");
    if (!disabled || std::strcmp(disabled, "1") != 0)
    {
        connecting_ = std::async(std::launch::async, &WSAccessibleLinux::Connect);
    }
}

GDBusConnection* WSAccessibleLinux::Connect()
{
    std::string address;
    if (auto* env = std::getenv("AT_SPI_BUS_ADDRESS"))
    {
        address = env;
    }
    if (address.empty() && std::getenv("DBUS_SESSION_BUS_ADDRESS"))
    {
        auto* session = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
        if (!session)
        {
            return nullptr;
        }
        auto* reply = g_dbus_connection_call_sync(session, "org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus",
                                                  "GetAddress", nullptr, G_VARIANT_TYPE("(s)"),
                                                  G_DBUS_CALL_FLAGS_NONE, 1500, nullptr, nullptr);
        if (reply)
        {
            const gchar* value = nullptr;
            g_variant_get(reply, "(&s)", &value);
            address = value;
            g_variant_unref(reply);
        }
        g_object_unref(session);
    }
    if (address.empty())
    {
        return nullptr;
    }
    auto flags = GDBusConnectionFlags(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                                      G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION);
    auto* bus = g_dbus_connection_new_for_address_sync(address.c_str(), flags, nullptr, nullptr, nullptr);
    if (bus)
    {
        g_dbus_connection_set_exit_on_close(bus, FALSE);
    }
    return bus;
}

// 总线连接在后台建立。所有控件访问都由原 epoll 调度器在 UI 线程执行。
void WSAccessibleLinux::Pump()
{
    if (connecting_.valid() && connecting_.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready)
    {
        bus_ = connecting_.get();
        if (bus_)
        {
            g_main_context_push_thread_default(context_);
            Register();
            g_main_context_pop_thread_default(context_);
        }
    }
    if (bus_ && !g_dbus_connection_is_closed(bus_))
    {
        for (int i = 0; i < 32 && g_main_context_iteration(context_, FALSE); ++i)
        {
        }
    }
    else if (!connecting_.valid())
    {
        return;
    }
    loop_.After(std::chrono::milliseconds(16),
                [weak = weak_from_this()]
                {
                    if (auto service = weak.lock())
                    {
                        service->Pump();
                    }
                });
}

void WSAccessibleLinux::Register()
{
    schema_ = g_dbus_node_info_new_for_xml(Schema().c_str(), nullptr);
    if (!schema_)
    {
        NimLog::Error("a11y.introspection.invalid");
        return;
    }
    static const GDBusSubtreeVTable subtree{WSBusMethods::Enumerate, WSBusMethods::Introspect,
                                            WSBusMethods::Dispatch};
    treeId_ = g_dbus_connection_register_subtree(bus_, "/org/a11y/atspi/accessible", &subtree,
                                                 G_DBUS_SUBTREE_FLAGS_DISPATCH_TO_UNENUMERATED_NODES, this,
                                                 nullptr, nullptr);
    cacheId_ = g_dbus_connection_register_object(
        bus_, "/org/a11y/atspi/cache", g_dbus_node_info_lookup_interface(schema_, "org.a11y.atspi.Cache"),
        WSBusMethods::Table(), this, nullptr, nullptr);
    if (!treeId_ || !cacheId_)
    {
        NimLog::Warn("a11y.register.failed");
        return;
    }
    busName_ = g_dbus_connection_get_unique_name(bus_);
    desktopBus_ = "org.a11y.atspi.Registry";
    desktopPath_ = "/org/a11y/atspi/accessible/root";
    g_dbus_connection_call(
        bus_, desktopBus_.c_str(), desktopPath_.c_str(), "org.a11y.atspi.Socket", "Embed",
        g_variant_new("((so))", busName_.c_str(), desktopPath_.c_str()), G_VARIANT_TYPE("((so))"),
        G_DBUS_CALL_FLAGS_NONE, 3000, nullptr,
        [](GObject* source, GAsyncResult* result, gpointer data)
        {
            std::unique_ptr<std::weak_ptr<WSAccessibleLinux>> weak(
                static_cast<std::weak_ptr<WSAccessibleLinux>*>(data));
            auto* reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, nullptr);
            if (!reply)
            {
                NimLog::Warn("a11y.embed.failed");
                return;
            }
            if (auto self = weak->lock())
            {
                const gchar* bus = nullptr;
                const gchar* path = nullptr;
                g_variant_get(reply, "((&s&o))", &bus, &path);
                self->desktopBus_ = bus;
                self->desktopPath_ = path;
            }
            g_variant_unref(reply);
        },
        new std::weak_ptr<WSAccessibleLinux>(weak_from_this()));
}

WSAccessibleLinux::~WSAccessibleLinux()
{
    if (connecting_.valid())
    {
        bus_ = connecting_.get();
    }
    if (bus_)
    {
        if (treeId_)
        {
            g_dbus_connection_call(bus_, "org.a11y.atspi.Registry", "/org/a11y/atspi/accessible/root",
                                   "org.a11y.atspi.Socket", "Unembed",
                                   g_variant_new("((so))", busName_.c_str(), "/org/a11y/atspi/accessible/root"),
                                   nullptr, G_DBUS_CALL_FLAGS_NONE, 500, nullptr, nullptr, nullptr);
            g_dbus_connection_unregister_subtree(bus_, treeId_);
        }
        if (cacheId_)
        {
            g_dbus_connection_unregister_object(bus_, cacheId_);
        }
        g_dbus_connection_close(bus_, nullptr, nullptr, nullptr);
        g_object_unref(bus_);
    }
    if (schema_)
    {
        g_dbus_node_info_unref(schema_);
    }
    g_main_context_unref(context_);
}

void WSAccessibleLinux::Visit(NimScene& scene, NimNode& node, uint64_t parent, bool enabled, NimRect origin)
{
    if (!node.visible || node.rect.w <= 0 || node.rect.h <= 0 || node.Get("accessibleHidden") == "true")
    {
        return;
    }
    enabled = enabled && node.enabled;
    auto window = scene.nativeWindow;
    auto focus = [&scene, ptr = &node, weak = std::weak_ptr<WSWidget>(node.widget)]
    {
        auto live = weak.lock();
        if (!live || !scene.Active())
        {
            return;
        }
        NimNode* found = nullptr;
        scene.Active()->Visit(
            [&](NimNode& item)
            {
                if (&item == ptr && item.widget == live && item.enabled && item.visible)
                {
                    found = &item;
                }
            });
        if (found)
        {
            scene.Focus(found);
        }
    };
    if (node.widget)
    {
        if (WSAccessibility::Hidden(*node.widget))
        {
            return;
        }
        parent = WSAccessibility::Add(window, node.widget, parent, std::move(focus), enabled);
    }
    else if (node.tag == "Label" || node.tag == "Button" || node.Editable())
    {
        WSAccessibleNode item;
        item.name = NimResources::Wide(node.Get("accessibleName"));
        if (item.name.empty())
        {
            item.name = node.Editable() || node.password ? node.name : node.text;
        }
        item.automationId = node.name;
        item.parent = parent;
        item.role = node.Editable()        ? WSAccessibleRole::Edit
                    : node.tag == "Button" ? WSAccessibleRole::Button
                                           : WSAccessibleRole::Text;
        item.state.password = node.password;
        item.state.readOnly = node.readonly;
        item.state.focusable = node.Interactive();
        item.state.focused = scene.focus_ == &node;
        item.state.enabled = enabled;
        if (node.Editable() && !node.password)
        {
            item.value = node.text;
            item.caret = node.caret;
            item.anchor = node.anchor;
        }
        item.bounds = WSAccessibleAdapter::Screen(node.rect, scene.nativeScale, origin);
        parent = WSAccessibility::Native(
            window, uintptr_t(&node), item,
            [&scene, name = node.name, ptr = &node](WSAccessibleAction action, const std::wstring& text)
            {
                auto* live = name.empty() ? nullptr : scene.Find(name);
                if (!live && name.empty() && scene.Active())
                {
                    scene.Active()->Visit(
                        [&](NimNode& item)
                        {
                            if (&item == ptr)
                            {
                                live = &item;
                            }
                        });
                }
                if (!live || live != ptr || !live->enabled || !live->visible)
                {
                    return false;
                }
                if (action == WSAccessibleAction::Focus)
                {
                    scene.Focus(live);
                    return true;
                }
                if (action == WSAccessibleAction::Invoke)
                {
                    scene.Activate(*live);
                    return true;
                }
                if (action == WSAccessibleAction::SetValue && live->Editable() && !live->readonly)
                {
                    live->SetText(text);
                    scene.Invalidate();
                    return true;
                }
                return false;
            });
    }
    for (size_t i = 0; i < node.children.size(); ++i)
    {
        if (node.tag != "TabBox" || node.tab == int(i))
        {
            Visit(scene, *node.children[i], parent, enabled, origin);
        }
    }
}

void WSAccessibleLinux::Collect(NimScene& scene, NimRect pixels, const std::wstring& title)
{
    auto id = scene.nativeWindow;
    if (!bus_ && !connecting_.valid() && !WSInspector::Enabled(id) && !WSAccessibility::Tree(id))
    {
        return;
    }
    WSAccessibility::Begin(id, pixels, title, scene.nativeScale, this);
    if (auto* active = scene.Active())
    {
        Visit(scene, *active, WSAccessibilityTree::Root, true, pixels);
    }
    WSAccessibility::End(id);
}

#endif
