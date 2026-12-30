#pragma once
#include "ui_components/WSDesktop.h"
#include <gio/gio.h>

// 在支持 StatusNotifierItem 的面板上使用会话总线，无需引入 GTK 或 Qt。
class WSStatusItem final
{
  public:
    std::function<void(bool, int, int)> request;
    ~WSStatusItem()
    {
        Stop();
    }
    bool Start(uintptr_t owner, const std::string& title)
    {
        if (!g_getenv("DBUS_SESSION_BUS_ADDRESS"))
        {
            return false;
        }
        bus_ = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
        if (!bus_)
        {
            return false;
        }
        name_ = "NIM" + std::to_string(owner);
        path_ = "/StatusNotifierItem/" + name_;
        title_ = title;
        context_ = g_main_context_new();
        descriptor_ = g_dbus_node_info_new_for_xml(R"xml(<node>
          <interface name="org.kde.StatusNotifierItem">
            <property name="Category" type="s" access="read"/>
            <property name="Id" type="s" access="read"/>
            <property name="Title" type="s" access="read"/>
            <property name="Status" type="s" access="read"/>
            <property name="IconName" type="s" access="read"/>
            <property name="ItemIsMenu" type="b" access="read"/>
            <property name="ToolTip" type="(sa(iiay)ss)" access="read"/>
            <method name="Activate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
            <method name="SecondaryActivate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
            <method name="ContextMenu"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
            <signal name="NewTitle"/><signal name="NewToolTip"/>
          </interface>
        </node>)xml",
                                                   nullptr);
        if (!descriptor_)
        {
            Stop();
            return false;
        }
        static const GDBusInterfaceVTable table = {Method, Property, nullptr};
        g_main_context_push_thread_default(context_);
        id_ = g_dbus_connection_register_object(bus_, path_.c_str(), descriptor_->interfaces[0], &table, this,
                                                nullptr, nullptr);
        g_main_context_pop_thread_default(context_);
        if (id_)
        {
            auto reply =
                g_dbus_connection_call_sync(bus_, "org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher",
                                            "org.kde.StatusNotifierWatcher", "RegisterStatusNotifierItem",
                                            g_variant_new("(s)", path_.c_str()), G_VARIANT_TYPE_UNIT,
                                            G_DBUS_CALL_FLAGS_NO_AUTO_START, 450, nullptr, nullptr);
            if (reply)
            {
                g_variant_unref(reply);
                return true;
            }
        }
        Stop();
        return false;
    }
    bool Active() const
    {
        return id_ && bus_ && !g_dbus_connection_is_closed(bus_);
    }
    void Stop()
    {
        if (id_)
        {
            g_dbus_connection_unregister_object(bus_, id_);
            id_ = 0;
        }
        if (descriptor_)
        {
            g_dbus_node_info_unref(descriptor_);
            descriptor_ = nullptr;
        }
        if (bus_)
        {
            g_object_unref(bus_);
            bus_ = nullptr;
        }
        if (context_)
        {
            g_main_context_unref(context_);
            context_ = nullptr;
        }
    }
    void Pump()
    {
        for (int pass = 0; pass < 16 && Active() && g_main_context_iteration(context_, FALSE); ++pass)
        {
        }
    }
    void Tooltip(std::string text)
    {
        title_ = std::move(text);
        for (auto signal : {"NewTitle", "NewToolTip"})
        {
            g_dbus_connection_emit_signal(bus_, nullptr, path_.c_str(), "org.kde.StatusNotifierItem", signal,
                                          nullptr, nullptr);
        }
    }

  private:
    GDBusConnection* bus_ = nullptr;
    GMainContext* context_ = nullptr;
    GDBusNodeInfo* descriptor_ = nullptr;
    guint id_ = 0;
    std::string path_, name_, title_;
    static void Method(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* method,
                       GVariant* parameters, GDBusMethodInvocation* invocation, gpointer data)
    {
        auto& self = *static_cast<WSStatusItem*>(data);
        int x = 0, y = 0;
        g_variant_get(parameters, "(ii)", &x, &y);
        g_dbus_method_invocation_return_value(invocation, nullptr);
        if (self.request)
        {
            self.request(g_str_equal(method, "ContextMenu"), x, y);
        }
    }
    static GVariant* Property(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* key,
                              GError**, gpointer data)
    {
        auto& self = *static_cast<WSStatusItem*>(data);
        if (g_str_equal(key, "Title"))
        {
            return g_variant_new_string(self.title_.c_str());
        }
        if (g_str_equal(key, "Id"))
        {
            return g_variant_new_string(self.name_.c_str());
        }
        if (g_str_equal(key, "ItemIsMenu"))
        {
            return g_variant_new_boolean(FALSE);
        }
        if (g_str_equal(key, "ToolTip"))
        {
            return g_variant_new("(sa(iiay)ss)", "application-x-executable", nullptr, self.title_.c_str(), "");
        }
        if (g_str_equal(key, "IconName"))
        {
            return g_variant_new_string("application-x-executable");
        }
        return g_variant_new_string(g_str_equal(key, "Status") ? "Active" : "ApplicationStatus");
    }
};
