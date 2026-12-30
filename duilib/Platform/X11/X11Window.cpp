#include "duilib/Widgets/WSOverlay.h"
#include "X11Window.h"
#include "duilib/Platform/Linux/Accessibility/WSAccessibleLinux.h"
#include "WSMonitors.h"
#include "runtime/linux/LinuxPump.h"
#include "duilib/Platform/Cairo/Canvas.h"
#include "duilib/Portable/Renderer.h"
#ifdef NIM_WITH_SKIA
#include "SkiaWindow.h"
#endif
#include "core/NimLog.h"
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <stdexcept>

NimX11Window::NimX11Window(NimDispatcher& dispatcher, NimScene& scene)
    : dispatcher_(dispatcher), scene_(scene), connection_(nullptr, xcb_disconnect)
{
    WSRenderer::Start();
    connection_.reset(xcb_connect(nullptr, &screenIndex_));
    if (!Connection() || xcb_connection_has_error(Connection()))
    {
        throw std::runtime_error("Cannot connect to DISPLAY");
    }
    auto it = xcb_setup_roots_iterator(xcb_get_setup(Connection()));
    for (int i = 0; i < screenIndex_ && it.rem; ++i)
    {
        xcb_screen_next(&it);
    }
    if (!it.rem)
    {
        throw std::runtime_error("No X11 screen");
    }
    screen_ = it.data;
    display_.pixels = {0, 0, screen_->width_in_pixels, screen_->height_in_pixels};
    monitors_ = WSMonitors::Query(screenIndex_);
    if (!monitors_.empty())
    {
        display_ = monitors_.front();
        scale_ = display_.scale;
    }
    if (auto* value = std::getenv("NIM_UI_SCALE"))
    {
        auto s = std::strtod(value, nullptr);
        if (std::isfinite(s) && s >= 0.75 && s <= 3)
        {
            fixedScale_ = scale_ = s;
        }
    }
}

NimX11Window::~NimX11Window()
{
    WSOverlay::Destroy(scene_.nativeWindow ? scene_.nativeWindow : id_);
    DetachRenderer();
    if (!managed_)
    {
        dispatcher_.SetFrame({});
    }
    scene_.onClose = {};
    scene_.onMinimize = {};
    scene_.onMaximize = {};
    scene_.moveWindow = {};
    scene_.onFocus = {};
    scene_.copy = {};
    scene_.paste = {};
    if (fd_ >= 0)
    {
        dispatcher_.Forget(fd_);
    }
    ReleaseInput();
    pending_.reset();
    candidate_.reset();
    surface_.reset();
    if (id_ && !closed_)
    {
        xcb_destroy_window(Connection(), id_);
    }
    xcb_flush(Connection());
}

xcb_atom_t NimX11Window::Atom(const char* name) const
{
    auto* reply =
        xcb_intern_atom_reply(Connection(), xcb_intern_atom(Connection(), 0, std::strlen(name), name), nullptr);
    if (!reply)
    {
        throw std::runtime_error("X11 atom unavailable");
    }
    const auto atom = reply->atom;
    std::free(reply);
    return atom;
}

void NimX11Window::Request(const char* type, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    xcb_client_message_event_t request{};
    request.response_type = XCB_CLIENT_MESSAGE;
    request.window = id_;
    request.format = 32;
    request.type = Atom(type);
    uint32_t values[] = {a, b, c, d, e};
    std::memcpy(request.data.data32, values, sizeof(values));
    xcb_send_event(Connection(), 0, screen_->root,
                   XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                   reinterpret_cast<char*>(&request));
}

void NimX11Window::Maximize()
{
    Request("_NET_WM_STATE", 2, Atom("_NET_WM_STATE_MAXIMIZED_VERT"), Atom("_NET_WM_STATE_MAXIMIZED_HORZ"), 1);
    maximized_ = !maximized_;
    if (auto* b = scene_.root->Find(L"maximize"))
    {
        b->SetText(maximized_ ? L"❐" : L"□");
    }
    scene_.Invalidate();
}

void NimX11Window::Show(const std::wstring& title)
{
    Create(title, 0, false);
    managed_ = false;
    dispatcher_.SetFrame(
        [this]
        {
            return Service();
        });
    Map();
}

void NimX11Window::Create(const std::wstring& title, uintptr_t owner, bool modal)
{
    managed_ = true;
    id_ = xcb_generate_id(Connection());
    w_ = std::min(display_.pixels.w, Screen().Pixel(scene_.root->width));
    h_ = std::min(display_.pixels.h - 40, Screen().Pixel(scene_.root->height));
    if (w_ <= 0 || h_ <= 0)
    {
        throw std::runtime_error("Invalid window size");
    }
    const uint32_t mask = XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_KEY_PRESS |
                          XCB_EVENT_MASK_KEY_RELEASE | XCB_EVENT_MASK_BUTTON_PRESS |
                          XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_POINTER_MOTION |
                          XCB_EVENT_MASK_FOCUS_CHANGE | XCB_EVENT_MASK_LEAVE_WINDOW;
    const uint32_t values[] = {0x101c2c, mask};
    auto result = xcb_create_window_checked(
        Connection(), screen_->root_depth, id_, screen_->root, display_.pixels.x + (display_.pixels.w - w_) / 2,
        display_.pixels.y + (display_.pixels.h - h_) / 2, w_, h_, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT,
        screen_->root_visual, XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK, values);
    if (auto* err = xcb_request_check(Connection(), result))
    {
        std::free(err);
        throw std::runtime_error("X11 create window failed");
    }
    ConfigureWindow(title);
#ifdef NIM_ENABLE_ACCESSIBILITY
    accessibleTitle_ = title;
    accessibility_ = WSAccessibleLinux::Attach(dispatcher_);
    UpdateScreenOrigin();
#endif
    EnableDrops();
    AttachRenderer();
    surface_ = CreateCanvas(WSRenderer::Current());
    InitInput();
    BindWindowEvents();
    ArrangeClient();
    scene_.nativeWindow = id_;
    scene_.nativeScale = scale_;
    scene_.root->Visit(
        [this](NimNode& node)
        {
            if (node.widget)
            {
                node.widget->window = id_;
                node.widget->scale = scale_;
            }
        });
    if (owner)
    {
        const uint32_t parent = static_cast<uint32_t>(owner);
        xcb_change_property(Connection(), XCB_PROP_MODE_REPLACE, id_, XCB_ATOM_WM_TRANSIENT_FOR,
                            XCB_ATOM_WINDOW, 32, 1, &parent);
        if (modal)
        {
            auto state = Atom("_NET_WM_STATE_MODAL");
            xcb_change_property(Connection(), XCB_PROP_MODE_APPEND, id_, Atom("_NET_WM_STATE"), XCB_ATOM_ATOM,
                                32, 1, &state);
        }
    }
    fd_ = xcb_get_file_descriptor(Connection());
    dispatcher_.Watch(fd_,
                      [this]
                      {
                          if (xcb_connection_has_error(Connection()))
                          {
                              throw std::runtime_error("X11 connection lost");
                          }
                      });
}

NimRect NimX11Window::ClientPixels() const
{
    auto cookie = xcb_translate_coordinates(Connection(), id_, screen_->root, 0, 0);
    std::unique_ptr<xcb_translate_coordinates_reply_t, decltype(&std::free)> point(
        xcb_translate_coordinates_reply(Connection(), cookie, nullptr), std::free);
    return {point ? point->dst_x : 0, point ? point->dst_y : 0, w_, h_};
}

#ifdef NIM_ENABLE_ACCESSIBILITY
void NimX11Window::UpdateScreenOrigin()
{
    auto rect = ClientPixels();
    clientX_ = rect.x;
    clientY_ = rect.y;
}

#endif

void NimX11Window::Map()
{
    SetVisible(true);
}

void NimX11Window::Activate()
{
    SetVisible(true);
    Request("_NET_ACTIVE_WINDOW", 1, XCB_CURRENT_TIME);
    xcb_flush(Connection());
}

void NimX11Window::SetVisible(bool visible)
{
    if (visible)
    {
        xcb_map_window(Connection(), id_);
        if (popup_ && !passive_)
        {
            xcb_set_input_focus(Connection(), XCB_INPUT_FOCUS_PARENT, id_, XCB_CURRENT_TIME);
        }
    }
    else
    {
        xcb_unmap_window(Connection(), id_);
    }
    xcb_flush(Connection());
}

void NimX11Window::PlacePopup(int x, int y, bool passive)
{
    popup_ = true;
    passive_ = passive;
    uint32_t bypass = 1;
    xcb_change_window_attributes(Connection(), id_, XCB_CW_OVERRIDE_REDIRECT, &bypass);
    auto kind = Atom(passive ? "_NET_WM_WINDOW_TYPE_NOTIFICATION" : "_NET_WM_WINDOW_TYPE_POPUP_MENU");
    xcb_change_property(Connection(), XCB_PROP_MODE_REPLACE, id_, Atom("_NET_WM_WINDOW_TYPE"), XCB_ATOM_ATOM,
                        32, 1, &kind);
    const uint32_t geometry[] = {uint32_t(x), uint32_t(y), XCB_STACK_MODE_ABOVE};
    xcb_configure_window(Connection(), id_,
                         XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y | XCB_CONFIG_WINDOW_STACK_MODE, geometry);
    xcb_flush(Connection());
}

bool NimX11Window::Service()
{
    return Alive() && Frame();
}

void NimX11Window::Block(bool value)
{
    blocked_ = std::max(0, blocked_ + (value ? 1 : -1));
    if (value)
    {
        scene_.CancelPointer();
    }
}

void NimX11Window::RequestClose()
{
    if (closed_ || blocked_)
    {
        return;
    }
    closed_ = true;
    if (id_)
    {
        xcb_destroy_window(Connection(), id_);
        xcb_flush(Connection());
    }
    if (onClosed)
    {
        onClosed();
    }
    else
    {
        dispatcher_.Stop();
    }
}

WSScreen NimX11Window::Screen() const
{
    return {display_.pixels, scale_};
}

// 以窗口覆盖面积最大的显示器为准。先准备新画布，避免输入坐标和画布短暂使用两种比例。
void NimX11Window::UpdateMonitor(bool reload)
{
    if (reload)
    {
        monitors_ = WSMonitors::Query(screenIndex_);
    }
    if (monitors_.empty())
    {
        return;
    }
    const auto cookie = xcb_translate_coordinates(Connection(), id_, screen_->root, 0, 0);
    std::unique_ptr<xcb_translate_coordinates_reply_t, decltype(&std::free)> origin(
        xcb_translate_coordinates_reply(Connection(), cookie, nullptr), std::free);
    if (!origin)
    {
        return;
    }
    display_ = WSMonitors::Select(monitors_, {origin->dst_x, origin->dst_y, w_, h_}, display_);
    double next = fixedScale_ > 0 ? fixedScale_ : display_.scale;
    if (std::abs(next - scale_) < 0.001)
    {
        return;
    }
    const double previous = scale_;
    scale_ = next;
    try
    {
        auto replacement = CreateCanvas(WSRenderer::Current());
        if (!replacement)
        {
            scale_ = previous;
            return;
        }
        pending_.reset();
        surface_ = std::move(replacement);
    }
    catch (...)
    {
        scale_ = previous;
        NimLog::Warn("ui.monitor.surface");
        return;
    }
    scene_.nativeScale = scale_;
    capturedButton_ = 0;
    scene_.CancelPointer();
    UpdateLimits();
    ArrangeClient();
    FocusInput();
}

// 窗口管理器需要标题、最小尺寸和关闭协议，必须在首次映射前设置。
void NimX11Window::ConfigureWindow(const std::wstring& title)
{
    protocols_ = Atom("WM_PROTOCOLS");
    close_ = Atom("WM_DELETE_WINDOW");
    clipboard_ = Atom("CLIPBOARD");
    utf8_ = Atom("UTF8_STRING");
    targets_ = Atom("TARGETS");
    selection_ = Atom("NIM_CLIPBOARD");
    auto property = [this](xcb_atom_t key, xcb_atom_t type, int fmt, size_t count, const void* data)
    {
        xcb_change_property(Connection(), XCB_PROP_MODE_REPLACE, id_, key, type, fmt, count, data);
    };
    const auto caption = NimResources::Utf8(title);
    property(Atom("_NET_WM_NAME"), utf8_, 8, caption.size(), caption.data());
    property(XCB_ATOM_WM_NAME, utf8_, 8, caption.size(), caption.data());
    const uint32_t processId = static_cast<uint32_t>(::getpid());
    property(Atom("_NET_WM_PID"), XCB_ATOM_CARDINAL, 32, 1, &processId);

    property(protocols_, XCB_ATOM_ATOM, 32, 1, &close_);
    if (scene_.root->Get("maximized") == "true")
    {
        xcb_atom_t states[] = {Atom("_NET_WM_STATE_MAXIMIZED_VERT"), Atom("_NET_WM_STATE_MAXIMIZED_HORZ")};
        property(Atom("_NET_WM_STATE"), XCB_ATOM_ATOM, 32, 2, states);
        maximized_ = true;
    }
    // 只有自绘标题栏需要请求窗口管理器隐藏系统边框。
    if (!scene_.nativeFrame)
    {
        const uint32_t motif[] = {2, 0, 0, 0, 0};
        const auto hints = Atom("_MOTIF_WM_HINTS");
        property(hints, hints, 32, 5, motif);
    }
    NimLog::Info(scene_.nativeFrame ? "ui.frame.native" : "ui.frame.custom");

    UpdateLimits();
}

void NimX11Window::UpdateLimits()
{
    uint32_t limits[18] = {};
    auto min = scene_.root->Insets("mininfo");
    limits[0] = 1 << 4;
    limits[5] = std::min(w_, int(min.left * scale_));
    limits[6] = std::min(h_, int(min.top * scale_));
    xcb_change_property(Connection(), XCB_PROP_MODE_REPLACE, id_, XCB_ATOM_WM_NORMAL_HINTS,
                        XCB_ATOM_WM_SIZE_HINTS, 32, 18, limits);
}

std::unique_ptr<WSWindowSurface> NimX11Window::CreateCanvas(WSRenderer::Backend backend)
{
    xcb_visualtype_t* visual = nullptr;
    for (auto depth = xcb_screen_allowed_depths_iterator(screen_); depth.rem; xcb_depth_next(&depth))
    {
        for (auto v = xcb_depth_visuals_iterator(depth.data); v.rem; xcb_visualtype_next(&v))
        {
            if (v.data->visual_id == screen_->root_visual)
            {
                visual = v.data;
            }
        }
    }
    if (!visual)
    {
        throw std::runtime_error("X11 visual unavailable");
    }
#ifdef NIM_WITH_SKIA
    if (backend == WSRenderer::Backend::Skia)
    {
        return std::make_unique<WSSkiaWindow>(Connection(), id_, screen_->root_depth, *visual, w_, h_, scale_);
    }
#endif
    if (backend != WSRenderer::Backend::Cairo)
    {
        throw std::runtime_error("Renderer unavailable on X11");
    }
    auto canvas = std::make_unique<CairoCanvas>(Connection(), id_, visual, w_, h_, scale_);
    if (!canvas->Ready())
    {
        throw std::runtime_error("Cairo surface creation failed");
    }
    return canvas;
}

bool NimX11Window::PrepareRenderer(WSRenderer::Backend backend)
{
    candidate_ = CreateCanvas(backend);
    return candidate_ != nullptr;
}

void NimX11Window::FinishRenderer(bool accept) noexcept
{
    if (!accept)
    {
        candidate_.reset();
        return;
    }
    pending_ = std::move(candidate_);
    scene_.Invalidate();
}

// 业务层发出窗口操作请求，由 X11 后端处理原生消息。
void NimX11Window::BindWindowEvents()
{
    scene_.onClose = [this]
    {
        RequestClose();
    };
    if (!scene_.nativeFrame || scene_.root->Get("windowcommands") == "true")
    {
        scene_.onMinimize = [this]
        {
            Request("WM_CHANGE_STATE", 3);
        };
        scene_.onMaximize = [this]
        {
            Maximize();
        };
        scene_.moveWindow = [this](int, int)
        {
            xcb_ungrab_pointer(Connection(), XCB_CURRENT_TIME);
            Request("_NET_WM_MOVERESIZE", rootX_, rootY_, 8, 1, 1);
        };
    }
    scene_.copy = [this](const auto& text)
    {
        Copy(text);
    };
    scene_.paste = [this]
    {
        pasteFocus_ = scene_.focusId;
        xcb_convert_selection(Connection(), id_, clipboard_, utf8_, selection_, XCB_CURRENT_TIME);
    };
    scene_.onFocus = [this]
    {
        FocusInput();
    };
}

// epoll 仅负责唤醒。XCB 还可能缓存了事件，休眠前总要检查一次用户态队列。
bool NimX11Window::Frame()
{
    int budget = 64;
    while (budget-- > 0)
    {
        std::unique_ptr<xcb_generic_event_t, decltype(&std::free)> e(xcb_poll_for_event(Connection()),
                                                                     std::free);
        if (!e)
        {
            break;
        }
        Event(*e);
        if (closed_)
        {
            return false;
        }
    }
    // 输入回调仍可能持有原画布，等这批事件处理完再替换。
    if (pending_)
    {
        surface_ = std::move(pending_);
        scene_.Invalidate();
    }
    if (scene_.NeedsFrame())
    {
        scene_.nativeWindow = id_;
        scene_.nativeScale = scale_;
        scene_.Draw(surface_->Canvas());
#ifdef NIM_ENABLE_ACCESSIBILITY
        if (accessibility_)
        {
            accessibility_->Collect(scene_, {clientX_, clientY_, w_, h_}, accessibleTitle_);
        }
#endif
        surface_->Present(scene_.LastPaint());
        auto caret = scene_.Cursor();
        const bool editing = scene_.Editing();
        if (editing != lastEditing_ ||
            (editing && (caret.x != lastCaret_.x || caret.Bottom() != lastCaret_.Bottom())))
        {
            lastCaret_ = caret;
            lastEditing_ = editing;
            FocusInput();
        }
    }
    if (scene_.Animated() && !tickPending_)
    {
        tickPending_ = true;
        dispatcher_.After(std::chrono::milliseconds(32),
                          [this, guard = std::weak_ptr<int>(lifetime_)]
                          {
                              if (guard.expired())
                              {
                                  return;
                              }
                              tickPending_ = false;
                              scene_.TickWidgets();
                          });
    }
    int cursor = scene_.CursorKind();
    if (cursor != cursor_)
    {
        cursor_ = cursor;
        xcb_change_window_attributes(Connection(), id_, XCB_CW_CURSOR, &cursors_[cursor]);
    }
    if (xcb_flush(Connection()) <= 0 || xcb_connection_has_error(Connection()))
    {
        throw std::runtime_error("X11 connection lost");
    }
    if (auto* queued = xcb_poll_for_queued_event(Connection()))
    {
        std::unique_ptr<xcb_generic_event_t, decltype(&std::free)> e(queued, std::free);
        Event(*e);
        return true;
    }
    return budget < 0 || pending_ != nullptr || scene_.NeedsFrame();
}

// XCB 事件坐标已经相对于客户区。按像素中心反算逻辑坐标，边框和宿主 DPI 不重复计算。
int NimX11Window::LogicalCoordinate(int pixel) const
{
    return Screen().Logical(pixel);
}

void NimX11Window::ArrangeClient()
{
    scene_.Arrange(LogicalCoordinate(w_ - 1) + 1, LogicalCoordinate(h_ - 1) + 1);
    scene_.Invalidate();
}

// 点击、滚轮和移动共用同一套客户区坐标。屏幕坐标只交给窗口管理器拖动窗口。
void NimX11Window::PointerButton(const xcb_button_press_event_t& event, bool pressed)
{
    if (event.event != id_)
    {
        return;
    }

    const int x = LogicalCoordinate(event.event_x);
    const int y = LogicalCoordinate(event.event_y);
    const auto button = event.detail;

    if (!pressed)
    {
        if (button == capturedButton_)
        {
            capturedButton_ = 0;
            scene_.Up(x, y);
        }
        return;
    }

    if (button >= 4 && button <= 7)
    {
        const bool horizontal = (event.state & XCB_MOD_MASK_SHIFT) || button >= 6;
        const int direction = (button == 4 || button == 6) ? -1 : 1;
        scene_.Wheel(x, y, direction, horizontal);
        return;
    }

    if (capturedButton_ || button < 1 || button > 3)
    {
        return;
    }
    if (button != 1)
    {
        lastClick_ = 0;
        if (scene_.AuxiliaryDown(x, y, button == 3, event.state & XCB_MOD_MASK_SHIFT,
                                 event.state & XCB_MOD_MASK_CONTROL))
        {
            capturedButton_ = button;
            return;
        }
        if (button == 2)
        {
            return;
        }
    }
    else
    {
        capturedButton_ = 1;
    }

    rootX_ = event.root_x;
    rootY_ = event.root_y;
    const bool twice = button == 1 && lastClick_ && event.time - lastClick_ < 390 && std::abs(x - lastX_) < 5 &&
                       std::abs(y - lastY_) < 5;
    lastX_ = x;
    lastY_ = y;
    lastClick_ = twice || button != 1 ? 0 : event.time;
    scene_.Down(surface_->Canvas(), x, y, twice, button == 3, event.state & XCB_MOD_MASK_SHIFT,
                event.state & XCB_MOD_MASK_CONTROL);
}

// 只在 X11 后端翻译原生消息，控件接收逻辑坐标和通用按键。
void NimX11Window::Event(xcb_generic_event_t& raw)
{
#ifdef NIM_XIM
    if (xim_ && xcb_xim_filter_event(xim_, &raw))
    {
        return;
    }
#endif
    const auto kind = raw.response_type & 0x7f;
    if (blocked_ && (kind == XCB_KEY_PRESS || kind == XCB_KEY_RELEASE || kind == XCB_BUTTON_PRESS ||
                     kind == XCB_BUTTON_RELEASE || kind == XCB_MOTION_NOTIFY || kind == XCB_CLIENT_MESSAGE))
    {
        return;
    }
    switch (kind)
    {
    case XCB_EXPOSE:
        scene_.Invalidate();
        break;
    case XCB_CONFIGURE_NOTIFY:
    {
        auto& e = reinterpret_cast<xcb_configure_notify_event_t&>(raw);
        UpdateMonitor(false);
#ifdef NIM_ENABLE_ACCESSIBILITY
        UpdateScreenOrigin();
        scene_.Invalidate();
#endif
        if (e.width != w_ || e.height != h_)
        {
            w_ = e.width;
            h_ = e.height;
            if (pending_)
            {
                pending_->Resize(w_, h_);
            }
            else
            {
                surface_->Resize(w_, h_);
            }
            capturedButton_ = 0;
            scene_.CancelPointer();
            ArrangeClient();
        }
        break;
    }
    case XCB_CLIENT_MESSAGE:
    {
        auto& e = reinterpret_cast<xcb_client_message_event_t&>(raw);
        if (DragEvent(e))
        {
            break;
        }
        if (e.type == protocols_ && e.data.data32[0] == close_)
        {
            if (scene_.dialog)
            {
                scene_.Dismiss();
            }
            else if (scene_.command && !scene_.root->Get("closecommand").empty())
            {
                scene_.command(NimResources::Wide(scene_.root->Get("closecommand")));
            }
            else
            {
                RequestClose();
            }
        }
        break;
    }
    case XCB_DESTROY_NOTIFY:
        if (reinterpret_cast<xcb_destroy_notify_event_t&>(raw).window == id_)
        {
            id_ = 0;
            blocked_ = 0;
            RequestClose();
        }
        break;
    case XCB_FOCUS_IN:
    case XCB_FOCUS_OUT:
        // X11 临时抓取鼠标时会发送焦点通知，不能中途丢掉按钮的按下状态。
        if (const auto mode = reinterpret_cast<xcb_focus_in_event_t&>(raw).mode;
            mode == XCB_NOTIFY_MODE_GRAB || mode == XCB_NOTIFY_MODE_UNGRAB)
        {
            break;
        }
        active_ = kind == XCB_FOCUS_IN;
        if (!active_ && popup_ && !passive_)
        {
            RequestClose();
            break;
        }
        if (active_)
        {
            UpdateMonitor(true);
        }
        if (!active_)
        {
            capturedButton_ = 0;
            scene_.CancelPointer();
        }
        FocusInput();
        break;
    case XCB_KEY_PRESS:
    case XCB_KEY_RELEASE:
        Keyboard(reinterpret_cast<xcb_key_press_event_t&>(raw), false);
        break;
    case XCB_BUTTON_PRESS:
    case XCB_BUTTON_RELEASE:
        PointerButton(reinterpret_cast<const xcb_button_press_event_t&>(raw), kind == XCB_BUTTON_PRESS);
        break;
    case XCB_MOTION_NOTIFY:
    {
        auto& e = reinterpret_cast<xcb_motion_notify_event_t&>(raw);
        scene_.Motion(surface_->Canvas(), LogicalCoordinate(e.event_x), LogicalCoordinate(e.event_y),
                      (e.state & XCB_MOD_MASK_SHIFT) != 0, (e.state & XCB_MOD_MASK_CONTROL) != 0);
        break;
    }
    case XCB_SELECTION_REQUEST:
        Reply(reinterpret_cast<xcb_selection_request_event_t&>(raw));
        break;
    case XCB_SELECTION_NOTIFY:
    {
        auto& notification = reinterpret_cast<xcb_selection_notify_event_t&>(raw);
        if (notification.selection == dragSelection_)
        {
            DropData(notification);
        }
        else
        {
            Paste(notification);
        }
        break;
    }
    case XCB_SELECTION_CLEAR:
        copied_.clear();
        break;
    case 0:
        NimLog::Warn("x11.protocol_error");
        break;
    }
}

std::unique_ptr<NimDispatcher> NimDesktop::NewDispatcher()
{
    return std::make_unique<NimDispatcher>(std::make_unique<LinuxPump>());
}

void NimDesktop::Run(NimDispatcher& dispatcher, NimScene& scene, const std::wstring& title)
{
    NimX11Window window(dispatcher, scene);
    window.Show(title);
    dispatcher.Run();
}
