#include "ui_components/WSDesktopPlatform.h"
#include "ui_components/Menu/WSMenuReader.h"
#include <glib.h>
#include <gio/gio.h>
#include <libxml/xmlreader.h>
#include <xcb/xcb.h>
#include <codecvt>
#include <locale>
#include <cstring>
#include <cstdlib>
#include "WSStatusItem.h"
#ifdef NIM_XSHAPE
#include <X11/extensions/shape.h>
#endif

class WSXDesktop final
{
  public:
    int index = 0;
    xcb_connection_t* connection = xcb_connect(nullptr, &index);
    xcb_screen_t* screen = nullptr;
    WSXDesktop()
    {
        if (!xcb_connection_has_error(connection))
        {
            auto it = xcb_setup_roots_iterator(xcb_get_setup(connection));
            for (int i = 0; i < index && it.rem; ++i)
            {
                xcb_screen_next(&it);
            }
            screen = it.rem ? it.data : nullptr;
        }
    }
    ~WSXDesktop()
    {
        xcb_disconnect(connection);
    }
    static std::string Utf8(const std::wstring& text)
    {
        return std::wstring_convert<std::codecvt_utf8<wchar_t>>().to_bytes(text);
    }
    static std::wstring Wide(const xmlChar* text)
    {
        return text ? std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(
                          reinterpret_cast<const char*>(text))
                    : std::wstring{};
    }
    xcb_atom_t Atom(const std::string& name) const
    {
        auto* reply = xcb_intern_atom_reply(connection,
                                            xcb_intern_atom(connection, 0, name.size(), name.data()), nullptr);
        auto atom = reply ? reply->atom : 0;
        std::free(reply);
        return atom;
    }
};

bool WSShadow::Apply(WSWindow& window, bool enabled, int radius)
{
    WSXDesktop desktop;
    if (!window.IsOpen() || !desktop.screen)
    {
        return false;
    }
    auto c = desktop.connection;
    auto id = window.Handle();
    uint32_t shadow = enabled ? 1 : 0;
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, id, desktop.Atom("_COMPTON_SHADOW"), XCB_ATOM_CARDINAL, 32, 1,
                        &shadow);
    uint32_t corner = enabled ? std::clamp(radius, 0, 64) : 0;
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, id, desktop.Atom("_NET_WM_WINDOW_CORNER_RADIUS"),
                        XCB_ATOM_CARDINAL, 32, 1, &corner);
#ifdef NIM_XSHAPE
    // 按物理像素生成圆角裁剪区域。关闭效果时恢复原始矩形。
    if (auto display = XOpenDisplay(nullptr))
    {
        int event = 0, error = 0;
        if (XShapeQueryExtension(display, &event, &error))
        {
            auto box = WSDesktopPlatform::Client(id);
            int r = std::min({window.Screen().Pixel(int(corner)), box.w / 2, box.h / 2});
            if (r <= 0)
            {
                XShapeCombineMask(display, id, ShapeBounding, 0, 0, None, ShapeSet);
            }
            else
            {
                std::vector<XRectangle> lines;
                for (int row = 0; row < r; ++row)
                {
                    double y = r - row - 0.5;
                    int inset = int(std::round(r - std::sqrt(r * r - y * y)));
                    auto width = static_cast<unsigned short>(box.w - 2 * inset);
                    lines.push_back({short(inset), short(row), width, 1});
                    lines.push_back({short(inset), short(box.h - 1 - row), width, 1});
                }
                lines.push_back({0, short(r), static_cast<unsigned short>(box.w),
                                 static_cast<unsigned short>(box.h - 2 * r)});
                XShapeCombineRectangles(display, id, ShapeBounding, 0, 0, lines.data(), int(lines.size()),
                                        ShapeSet, Unsorted);
            }
        }
        XCloseDisplay(display);
    }
#endif
    // 由合成器绘制窗口外的阴影，不在 X11 上创建拦截鼠标的透明窗口。
    auto selection = desktop.Atom("_NET_WM_CM_S" + std::to_string(desktop.index));
    auto reply = xcb_get_selection_owner_reply(c, xcb_get_selection_owner(c, selection), nullptr);
    bool supported = reply && reply->owner;
    std::free(reply);
    return supported;
}

bool WSMenuReader::Parse(const std::wstring& xml)
{
    auto data = WSXDesktop::Utf8(xml);
    std::unique_ptr<xmlTextReader, decltype(&xmlFreeTextReader)> reader(
        xmlReaderForMemory(data.data(), int(data.size()), nullptr, "UTF-8",
                           XML_PARSE_NONET | XML_PARSE_NOBLANKS),
        xmlFreeTextReader);
    if (!reader)
    {
        return false;
    }
    auto r = reader.get();
    int status;
    while ((status = xmlTextReaderRead(r)) == 1)
    {
        int type = xmlTextReaderNodeType(r);
        if (type == XML_READER_TYPE_ELEMENT)
        {
            auto name = WSXDesktop::Wide(xmlTextReaderConstLocalName(r));
            bool empty = xmlTextReaderIsEmptyElement(r) == 1;
            Attributes fields;
            while (xmlTextReaderMoveToNextAttribute(r) == 1)
            {
                fields[WSXDesktop::Wide(xmlTextReaderConstLocalName(r))] =
                    WSXDesktop::Wide(xmlTextReaderConstValue(r));
            }
            xmlTextReaderMoveToElement(r);
            if (!Begin(name, std::move(fields)) || (empty && !End()))
            {
                return false;
            }
        }
        else if (type == XML_READER_TYPE_DOCUMENT_TYPE || (type == XML_READER_TYPE_END_ELEMENT && !End()))
        {
            return false;
        }
    }
    return status == 0;
}

bool WSDesktopPlatform::Notify(WSWindow&, const std::wstring& title, const std::wstring& text,
                               WSMessageKind kind)
{
    auto bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
    if (!bus)
    {
        return false;
    }
    const char* icon = kind == WSMessageKind::Error     ? "dialog-error"
                       : kind == WSMessageKind::Warning ? "dialog-warning"
                                                        : "dialog-information";
    auto escaped = g_markup_escape_text(WSXDesktop::Utf8(text).c_str(), -1);
    auto message = g_variant_new("(susssasa{sv}i)", "NIM", 0u, icon, WSXDesktop::Utf8(title).c_str(), escaped,
                                 nullptr, nullptr, -1);
    auto reply = g_dbus_connection_call_sync(
        bus, "org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications",
        "Notify", message, G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 600, nullptr, nullptr);
    g_free(escaped);
    g_object_unref(bus);
    if (!reply)
    {
        return false;
    }
    g_variant_unref(reply);
    return true;
}

// 遵循 XEmbed 托盘协议。未提供托盘宿主的桌面返回 false，避免隐藏后无法恢复主窗口。
class WSTrayIcon::Impl final
{
  public:
    WSXDesktop desktop;
    WSStatusItem status;
    xcb_window_t id = 0;
    uintptr_t owner = 0;
    xcb_gcontext_t gc = 0;
    WSConnection timer;
    std::function<void()> activate;
    WSMenu::Result chosen;
    std::vector<WSMenuItem> menu;
    void Tooltip(const std::wstring& text)
    {
        auto data = WSXDesktop::Utf8(text);
        if (status.Active())
        {
            status.Tooltip(data);
            return;
        }
        xcb_change_property(desktop.connection, XCB_PROP_MODE_REPLACE, id, desktop.Atom("_NET_WM_NAME"),
                            desktop.Atom("UTF8_STRING"), 8, data.size(), data.data());
        xcb_flush(desktop.connection);
    }
    bool Dock()
    {
        if (!desktop.screen)
        {
            return false;
        }
        auto c = desktop.connection;
        auto name = desktop.Atom("_NET_SYSTEM_TRAY_S" + std::to_string(desktop.index));
        auto reply = xcb_get_selection_owner_reply(c, xcb_get_selection_owner(c, name), nullptr);
        auto tray = reply ? reply->owner : 0;
        std::free(reply);
        if (!tray)
        {
            return false;
        }
        id = xcb_generate_id(c);
        uint32_t flags[]{0x087d85, XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_BUTTON_RELEASE |
                                       XCB_EVENT_MASK_STRUCTURE_NOTIFY};
        xcb_create_window(c, XCB_COPY_FROM_PARENT, id, desktop.screen->root, 0, 0, 24, 24, 0,
                          XCB_WINDOW_CLASS_INPUT_OUTPUT, desktop.screen->root_visual,
                          XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK, flags);
        gc = xcb_generate_id(c);
        uint32_t white[]{0xffffff, 3};
        xcb_create_gc(c, gc, id, XCB_GC_FOREGROUND | XCB_GC_LINE_WIDTH, white);
        uint32_t hints[]{0, 1};
        auto info = desktop.Atom("_XEMBED_INFO");
        xcb_change_property(c, XCB_PROP_MODE_REPLACE, id, info, info, 32, 2, hints);
        xcb_client_message_event_t dock{};
        dock.response_type = XCB_CLIENT_MESSAGE;
        dock.format = 32;
        dock.window = tray;
        dock.type = desktop.Atom("_NET_SYSTEM_TRAY_OPCODE");
        dock.data.data32[2] = id;
        xcb_send_event(c, 0, tray, 0, reinterpret_cast<const char*>(&dock));
        return xcb_flush(c) > 0;
    }
    void Request(bool context, int x, int y)
    {
        auto window = WSWindow::FromHandle(owner);
        if (!window)
        {
            return;
        }
        if (context)
        {
            auto area = WSDesktopPlatform::Client(owner);
            auto screen = window->Screen();
            WSMenu::Show(*window, {screen.Logical(x - area.x), screen.Logical(y - area.y), 0, 0}, menu, chosen);
        }
        else if (activate)
        {
            activate();
        }
        else
        {
            window->Activate();
        }
    }
    void Poll()
    {
        if (status.Active())
        {
            status.Pump();
            return;
        }
        auto window = WSWindow::FromHandle(owner);
        auto c = desktop.connection;
        if (!window || xcb_connection_has_error(c))
        {
            id = 0;
            timer.Disconnect();
            return;
        }
        while (auto event = xcb_poll_for_event(c))
        {
            auto kind = event->response_type & 127;
            if (kind == XCB_EXPOSE)
            {
                xcb_point_t points[] = {{6, 19}, {6, 5}, {18, 19}, {18, 5}};
                xcb_poly_line(c, XCB_COORD_MODE_ORIGIN, id, gc, 4, points);
                xcb_flush(c);
            }
            else if (kind == XCB_BUTTON_RELEASE)
            {
                auto button = *reinterpret_cast<xcb_button_release_event_t*>(event);
                std::free(event);
                if (button.detail == 1 || button.detail == 3)
                {
                    Request(button.detail == 3, button.root_x, button.root_y);
                }
                return;
            }
            else if (kind == XCB_DESTROY_NOTIFY)
            {
                id = 0;
                timer.Disconnect();
                window->Activate();
            }
            std::free(event);
        }
    }
};

WSTrayIcon::WSTrayIcon() = default;
WSTrayIcon::~WSTrayIcon() = default;

bool WSTrayIcon::Show(WSWindow& window, const std::wstring& tooltip, std::vector<WSMenuItem> menu,
                      WSMenu::Result chosen, std::function<void()> activate)
{
    Hide();
    auto state = std::make_shared<Impl>();
    if (!window.IsOpen() ||
        (!state->status.Start(window.Handle(), WSXDesktop::Utf8(tooltip)) && !state->Dock()))
    {
        return false;
    }
    state->owner = window.Handle();
    state->menu = std::move(menu);
    state->chosen = std::move(chosen);
    state->activate = std::move(activate);
    state->Tooltip(tooltip);
    auto weak = std::weak_ptr<Impl>(state);
    state->status.request = [weak](bool menu, int x, int y)
    {
        if (auto current = weak.lock())
        {
            current->Request(menu, x, y);
        }
    };
    state->timer = window.Dispatcher().Repeat(std::chrono::milliseconds(60),
                                              [weak]
                                              {
                                                  if (auto current = weak.lock())
                                                  {
                                                      current->Poll();
                                                  }
                                              });
    window.OnClosed(
        [weak]
        {
            if (auto current = weak.lock())
            {
                current->timer.Disconnect();
                current->status.Stop();
                if (current->id)
                {
                    xcb_destroy_window(current->desktop.connection, current->id);
                    xcb_flush(current->desktop.connection);
                    current->id = 0;
                }
            }
        });
    impl_ = std::move(state);
    return Visible();
}

void WSTrayIcon::Hide()
{
    impl_.reset();
}

bool WSTrayIcon::Visible() const
{
    return impl_ && (impl_->id || impl_->status.Active());
}

void WSTrayIcon::SetTooltip(const std::wstring& text)
{
    if (Visible())
    {
        impl_->Tooltip(text);
    }
}
