#include "WSCEF.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <xcb/xcb.h>
#endif

class WSCefView final
{
  public:
    using Handler = WSCefHandler<cef_render_handler_t>;
    static void CEF_CALLBACK View(cef_render_handler_t* self, cef_browser_t* value, cef_rect_t* rect)
    {
        WSCefRef<cef_browser_t> browser(value);
        auto state = Handler::Owner(self);
        *rect = {0, 0, state ? std::max(1, state->area.w) : 1, state ? std::max(1, state->area.h) : 1};
    }
    static int CEF_CALLBACK Screen(cef_render_handler_t* self, cef_browser_t* value, cef_screen_info_t* info)
    {
        WSCefRef<cef_browser_t> browser(value);
        auto state = Handler::Owner(self);
        auto parent = state ? WSWindow::FromHandle(state->owner) : nullptr;
        if (!parent)
        {
            return 0;
        }
        auto screen = parent->Screen();
        auto r = screen.pixels;
        info->device_scale_factor = float(state->scale);
        info->rect = {screen.Logical(r.x), screen.Logical(r.y), screen.Logical(r.w), screen.Logical(r.h)};
        info->available_rect = info->rect;
        return 1;
    }
    static int CEF_CALLBACK Point(cef_render_handler_t* self, cef_browser_t* value, int x, int y, int* sx,
                                  int* sy)
    {
        WSCefRef<cef_browser_t> browser(value);
        auto state = Handler::Owner(self);
        if (!state)
        {
            return 0;
        }
        auto owner = WSWindow::FromHandle(state->owner);
        if (!owner)
        {
            return 0;
        }
        WSScreen screen{{}, state->scale};
        auto client = owner->ClientPixels();
        *sx = client.x + screen.Pixel(state->area.x + x);
        *sy = client.y + screen.Pixel(state->area.y + y);
        return 1;
    }
    static void CEF_CALLBACK Popup(cef_render_handler_t* self, cef_browser_t* value, int show)
    {
        WSCefRef<cef_browser_t> browser(value);
        if (auto state = Handler::Owner(self); state && !show)
        {
            state->popupPixels.clear();
            state->Repaint();
        }
    }
    static void CEF_CALLBACK Size(cef_render_handler_t* self, cef_browser_t* value, const cef_rect_t* rect)
    {
        WSCefRef<cef_browser_t> browser(value);
        if (auto state = Handler::Owner(self))
        {
            state->popup = {rect->x, rect->y, rect->width, rect->height};
        }
    }
    static void CEF_CALLBACK Caret(cef_render_handler_t* self, cef_browser_t* value, const cef_range_t*,
                                   size_t count, const cef_rect_t* boxes)
    {
        WSCefRef<cef_browser_t> browser(value);
        if (auto state = Handler::Owner(self); state && count)
        {
            auto& rect = boxes[count - 1];
            state->SetCaret({state->area.x + rect.x + rect.width, state->area.y + rect.y, 1, rect.height});
        }
    }
    // CEF 缓冲只在回调期间有效。尺寸变化时重建，之后只复制需要更新的行。
    static void CEF_CALLBACK Paint(cef_render_handler_t* self, cef_browser_t* value,
                                   cef_paint_element_type_t type, size_t count, const cef_rect_t* dirty,
                                   const void* data, int w, int h)
    {
        WSCefRef<cef_browser_t> browser(value);
        auto state = Handler::Owner(self);
        if (!state || state->closed || !data || w <= 0 || h <= 0 || size_t(w) * h > 67108864)
        {
            return;
        }
        bool popup = type == PET_POPUP;
        auto& pixels = popup ? state->popupPixels : state->pixels;
        int& width = popup ? state->popupWidth : state->width;
        int& height = popup ? state->popupHeight : state->height;
        auto source = static_cast<const uint32_t*>(data);
        if (width != w || height != h || pixels.empty() || !count)
        {
            try
            {
                pixels.assign(source, source + size_t(w) * h);
            }
            catch (const std::bad_alloc&)
            {
                return;
            }
            width = w;
            height = h;
        }
        else
        {
            for (size_t i = 0; i < count; ++i)
            {
                auto r = dirty[i];
                if (r.x < 0 || r.y < 0 || r.width <= 0 || r.height <= 0 || r.x > w - r.width ||
                    r.y > h - r.height)
                {
                    continue;
                }
                for (int y = r.y; y < r.y + r.height; ++y)
                {
                    auto offset = size_t(y) * w + r.x;
                    std::copy_n(source + offset, r.width, pixels.data() + offset);
                }
            }
        }
        state->Repaint();
    }
};

cef_render_handler_t* CEF_CALLBACK WSBrowserState::Renderer(cef_client_t* client)
{
    auto handler = new WSCefView::Handler(WSCefHandler<cef_client_t>::Owner(client));
    handler->get_view_rect = WSCefView::View;
    handler->get_screen_info = WSCefView::Screen;
    handler->get_screen_point = WSCefView::Point;
    handler->on_paint = WSCefView::Paint;
    handler->on_popup_show = WSCefView::Popup;
    handler->on_popup_size = WSCefView::Size;
    handler->on_ime_composition_range_changed = WSCefView::Caret;
    return handler;
}

void WSBrowserState::SetCaret(NimRect caret)
{
    if (auto control = widget.lock())
    {
        control->inputCaret_ = caret;
    }
}

void WSBrowserState::Repaint()
{
    if (auto control = widget.lock())
    {
        control->InvalidatePaint(area);
    }
}

void WSBrowserState::Position(NimRect bounds, double dpi)
{
    bool resized = bounds.w != area.w || bounds.h != area.h;
    bool moved = area.x != bounds.x || area.y != bounds.y;
    bool scaled = scale != dpi;
    area = bounds;
    scale = dpi > 0 ? dpi : 1;
    if (!host || closed || !(moved || resized || scaled))
    {
        return;
    }
    if (native)
    {
        NativeBounds(bounds.w > 0 && bounds.h > 0);
    }
    else
    {
        if (scaled || moved)
        {
            host->notify_screen_info_changed(host);
        }
        if (resized || scaled)
        {
            host->was_resized(host);
        }
    }
}

void WSBrowserState::NativeBounds(bool visible)
{
    if (!host || closed)
    {
        return;
    }
    auto handle = host->get_window_handle(host);
    auto r = WSScreen{{}, scale}.ToPixels(area);
    if (!handle)
    {
        return;
    }
#ifdef _WIN32
    ::SetWindowPos(handle, nullptr, r.x, r.y, std::max(1, r.w), std::max(1, r.h),
                   SWP_NOZORDER | SWP_NOACTIVATE | (visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
#else
    auto connection = xcb_connect(nullptr, nullptr);
    if (!xcb_connection_has_error(connection))
    {
        const uint32_t values[] = {uint32_t(r.x), uint32_t(r.y), uint32_t(std::max(1, r.w)),
                                   uint32_t(std::max(1, r.h))};
        xcb_configure_window(connection, handle,
                             XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y | XCB_CONFIG_WINDOW_WIDTH |
                                 XCB_CONFIG_WINDOW_HEIGHT,
                             values);
        if (visible)
        {
            xcb_map_window(connection, handle);
        }
        else
        {
            xcb_unmap_window(connection, handle);
        }
        xcb_flush(connection);
    }
    xcb_disconnect(connection);
#endif
}

void WSBrowserState::Focus(bool value)
{
    if (host && !closed && focus != value)
    {
        focus = value;
        host->set_focus(host, value);
    }
}

void WSBrowserState::Render(NimCanvas& canvas)
{
    if (closed || !WSBrowserRuntime::Active())
    {
        canvas.Text(area, L"浏览器未就绪", 0xff65758a, 14, 1);
    }
    else if (!native && !pixels.empty())
    {
        canvas.Save(area);
        canvas.Pixels(area, pixels.data(), width, height);
        if (!popupPixels.empty())
        {
            canvas.Pixels({area.x + popup.x, area.y + popup.y, popup.w, popup.h}, popupPixels.data(),
                          popupWidth, popupHeight);
        }
        canvas.Restore();
    }
}

bool WSBrowserState::Input(const WSInput& e)
{
    using Type = WSInput::Type;
    using Key = WSInput::Key;
    if (!host || native || closed)
    {
        return false;
    }
    uint32_t flags = (e.shift ? EVENTFLAG_SHIFT_DOWN : 0) | (e.ctrl ? EVENTFLAG_CONTROL_DOWN : 0);
    if (e.type == Type::Key)
    {
        Focus(true);
        if (!e.text.empty() && e.key != Key::Paste && !e.ctrl)
        {
            CefString text(e.text);
            host->ime_commit_text(host, text.GetStruct(), nullptr, 0);
            return true;
        }
        static const std::map<Key, int> keys = {
            {Key::Left, 37},  {Key::Right, 39},     {Key::Up, 38},     {Key::Down, 40},   {Key::Home, 36},
            {Key::End, 35},   {Key::Enter, 13},     {Key::Back, 8},    {Key::Delete, 46}, {Key::Escape, 27},
            {Key::Space, 32}, {Key::Copy, 'C'},     {Key::Paste, 'V'}, {Key::Cut, 'X'},   {Key::Undo, 'Z'},
            {Key::Redo, 'Y'}, {Key::SelectAll, 'A'}};
#ifdef _WIN32
        // Windows 后续的 WM_CHAR 会交付空格，避免同一个按键被插入两次。
        if (e.key == Key::Space)
        {
            return true;
        }
#endif
        auto it = keys.find(e.key);
        if (it == keys.end())
        {
            return false;
        }
        cef_key_event_t key{};
        key.size = sizeof(key);
        key.modifiers = flags;
        key.windows_key_code = it->second;
        key.type = KEYEVENT_RAWKEYDOWN;
        host->send_key_event(host, &key);
        if (e.key == Key::Enter)
        {
            key.type = KEYEVENT_CHAR;
            key.character = key.unmodified_character = 13;
            host->send_key_event(host, &key);
        }
        key.type = KEYEVENT_KEYUP;
        host->send_key_event(host, &key);
        return true;
    }
    if (e.type == Type::Blur || e.type == Type::Cancel)
    {
        left = right = false;
        host->send_capture_lost_event(host);
        Focus(false);
        return true;
    }
    cef_mouse_event_t mouse{e.x - area.x, e.y - area.y, flags};
    if (left)
    {
        mouse.modifiers |= EVENTFLAG_LEFT_MOUSE_BUTTON;
    }
    if (right)
    {
        mouse.modifiers |= EVENTFLAG_RIGHT_MOUSE_BUTTON;
    }
    if (e.type == Type::Wheel)
    {
        host->send_mouse_wheel_event(host, &mouse, 0, -120 * std::clamp(e.delta, -8, 8));
    }
    else if (e.type == Type::Move || e.type == Type::Leave)
    {
        host->send_mouse_move_event(host, &mouse, e.type == Type::Leave);
    }
    else if (e.type == Type::Context)
    {
        if (!right)
        {
            host->send_mouse_click_event(host, &mouse, MBT_RIGHT, 0, 1);
        }
        host->send_mouse_click_event(host, &mouse, MBT_RIGHT, 1, 1);
        right = false;
    }
    else if (e.Click() || e.type == Type::Release || e.type == Type::RightPress || e.type == Type::MiddlePress)
    {
        Focus(true);
        bool release = e.type == Type::Release;
        if (!release)
        {
            left = e.Click();
            right = e.type == Type::RightPress;
        }
        auto button = left ? MBT_LEFT : right ? MBT_RIGHT : MBT_MIDDLE;
        host->send_mouse_click_event(host, &mouse, button, release, e.type == Type::Double ? 2 : 1);
        if (release)
        {
            left = right = false;
        }
    }
    else
    {
        return false;
    }
    return true;
}
