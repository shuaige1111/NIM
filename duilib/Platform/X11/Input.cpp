#include "duilib/Widgets/WSOverlay.h"
#include "X11Window.h"
#include "core/NimLog.h"
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#ifdef NIM_XIM
#include <xcb-imdkit/encoding.h>
#endif

void NimX11Window::InitInput()
{
    auto font = xcb_generate_id(Connection());
    xcb_open_font(Connection(), font, 6, "cursor");
    const int glyphs[] = {68, 152, 60};
    for (int i = 0; i < 3; ++i)
    {
        cursors_[i] = xcb_generate_id(Connection());
        xcb_create_glyph_cursor(Connection(), cursors_[i], font, font, glyphs[i], glyphs[i] + 1, 0, 0, 0, 65535,
                                65535, 65535);
    }
    xcb_close_font(Connection(), font);
    context_ = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (!context_)
    {
        throw std::runtime_error("XKB context initialization failed");
    }
    if (xkb_x11_setup_xkb_extension(Connection(), 1, 0, XKB_X11_SETUP_XKB_EXTENSION_NO_FLAGS, nullptr, nullptr,
                                    nullptr, nullptr))
    {
        int device = xkb_x11_get_core_keyboard_device_id(Connection());
        if (device >= 0)
        {
            map_ = xkb_x11_keymap_new_from_device(context_, Connection(), device, XKB_KEYMAP_COMPILE_NO_FLAGS);
        }
    }
    if (!map_)
    {
        map_ = xkb_keymap_new_from_names(context_, nullptr, XKB_KEYMAP_COMPILE_NO_FLAGS);
    }
    if (!map_ || !(state_ = xkb_state_new(map_)))
    {
        throw std::runtime_error("Cannot read keyboard map");
    }
#ifdef NIM_XIM
    // 没有输入法服务时走 XKB。存在 XIM 时只在收到提交或转发事件后插入文字。
    const auto* modifiers = std::getenv("XMODIFIERS");
    if (!modifiers || !*modifiers)
    {
        return;
    }
    xcb_compound_text_init();
    xim_ = xcb_xim_create(Connection(), screenIndex_, nullptr);
    if (!xim_)
    {
        return;
    }
    callbacks_.forward_event = [](xcb_xim_t*, xcb_xic_t, xcb_key_press_event_t* event, void* data)
    {
        static_cast<NimX11Window*>(data)->Keyboard(*event, true);
    };
    callbacks_.commit_string =
        [](xcb_xim_t*, xcb_xic_t, uint32_t, char* text, uint32_t n, uint32_t*, size_t, void* data)
    {
        auto& self = *static_cast<NimX11Window*>(data);
        if (!text || !n || !self.scene_.Editing())
        {
            return;
        }
        size_t size = 0;
        auto* utf = xcb_compound_text_to_utf8(text, n, &size);
        if (utf)
        {
            self.scene_.Paste(NimResources::Wide(std::string(utf, size)));
            std::free(utf);
        }
    };
    callbacks_.disconnected = [](xcb_xim_t*, void* data)
    {
        static_cast<NimX11Window*>(data)->ic_ = 0;
    };
    xcb_xim_set_im_callback(xim_, &callbacks_, this);
    xcb_xim_open(
        xim_,
        [](xcb_xim_t* im, void* data)
        {
            auto& self = *static_cast<NimX11Window*>(data);
            uint32_t style = XCB_IM_PreeditNothing | XCB_IM_StatusNothing;
            xcb_xim_create_ic(
                im,
                [](xcb_xim_t*, xcb_xic_t id, void* p)
                {
                    auto& window = *static_cast<NimX11Window*>(p);
                    window.ic_ = id;
                    window.FocusInput();
                },
                data, XCB_XIM_XNInputStyle, &style, XCB_XIM_XNClientWindow, &self.id_, XCB_XIM_XNFocusWindow,
                &self.id_, nullptr);
        },
        true, this);
#endif
}

void NimX11Window::FocusInput()
{
#ifdef NIM_XIM
    if (!xim_ || !ic_)
    {
        return;
    }
    if (active_ && scene_.Editing())
    {
        xcb_xim_set_ic_focus(xim_, ic_);
        auto r = scene_.Cursor();
        xcb_xim_ext_move(xim_, ic_, int((r.x + 6) * scale_), int(r.Bottom() * scale_));
    }
    else
    {
        xcb_xim_unset_ic_focus(xim_, ic_);
    }
#endif
}

void NimX11Window::ReleaseInput()
{
#ifdef NIM_XIM
    if (xim_)
    {
        if (ic_)
        {
            xcb_xim_destroy_ic(xim_, ic_, nullptr, nullptr);
        }
        xcb_xim_close(xim_);
        xcb_xim_destroy(xim_);
    }
#endif
    if (state_)
    {
        xkb_state_unref(state_);
    }
    if (map_)
    {
        xkb_keymap_unref(map_);
    }
    if (context_)
    {
        xkb_context_unref(context_);
    }
}

void NimX11Window::Keyboard(xcb_key_press_event_t& event, bool forwarded)
{
    const bool release = (event.response_type & 127) == XCB_KEY_RELEASE;
    NimInput input;
    input.shift = (event.state & XCB_MOD_MASK_SHIFT) != 0;
    input.ctrl = (event.state & XCB_MOD_MASK_CONTROL) != 0;
    xkb_state_update_mask(state_, event.state & 255, 0, 0, 0, 0, (event.state >> 13) & 3);
    const auto sym = xkb_state_key_get_one_sym(state_, event.detail);
#ifdef NIM_XIM
    if (!forwarded && xim_ && ic_ && scene_.Editing() && !input.ctrl &&
        xcb_xim_forward_event(xim_, ic_, &event))
    {
        return;
    }
#endif
    if (release)
    {
        return;
    }
    if (sym == XKB_KEY_F12 && WSInspector::Toggle(id_))
    {
        scene_.Invalidate();
        return;
    }
    const auto letter = xkb_keysym_to_lower(sym);
    if (!(event.state & (XCB_MOD_MASK_1 | XCB_MOD_MASK_4)) && letter >= XKB_KEY_a && letter <= XKB_KEY_z)
    {
        input.letter = char('a' + letter - XKB_KEY_a);
    }
    using K = NimInput::Key;
    switch (xkb_keysym_to_lower(sym))
    {
    case XKB_KEY_Up:
        input.key = K::Up;
        break;
    case XKB_KEY_Down:
        input.key = K::Down;
        break;
    case XKB_KEY_Left:
        input.key = K::Left;
        break;
    case XKB_KEY_Right:
        input.key = K::Right;
        break;
    case XKB_KEY_Home:
        input.key = K::Home;
        break;
    case XKB_KEY_End:
        input.key = K::End;
        break;
    case XKB_KEY_Page_Up:
        input.key = K::Prev;
        break;
    case XKB_KEY_Page_Down:
        input.key = K::Next;
        break;
    case XKB_KEY_Tab:
    case XKB_KEY_ISO_Left_Tab:
        input.key = K::Tab;
        break;
    case XKB_KEY_Return:
    case XKB_KEY_KP_Enter:
        input.key = K::Enter;
        break;
    case XKB_KEY_Escape:
        input.key = K::Escape;
        break;
    case XKB_KEY_BackSpace:
        input.key = K::Back;
        break;
    case XKB_KEY_Delete:
        input.key = K::Delete;
        break;
    case XKB_KEY_space:
        input.key = K::Space;
        break;
    case XKB_KEY_a:
        input.key = K::A;
        break;
    case XKB_KEY_c:
        input.key = K::C;
        break;
    case XKB_KEY_v:
        input.key = K::V;
        break;
    case XKB_KEY_x:
        input.key = K::X;
        break;
    case XKB_KEY_z:
        input.key = K::Z;
        break;
    }
    auto cp = xkb_state_key_get_utf32(state_, event.detail);
    if (!input.ctrl && cp >= 32 && cp != 127)
    {
        input.text += wchar_t(cp);
    }
    scene_.Key(input);
}

void NimX11Window::Copy(const std::wstring& text)
{
    if (text.empty())
    {
        return;
    }
    copied_ = NimResources::Utf8(text);
    xcb_set_selection_owner(Connection(), id_, clipboard_, XCB_CURRENT_TIME);
}

void NimX11Window::Reply(xcb_selection_request_event_t& req)
{
    xcb_selection_notify_event_t event{};
    event.response_type = XCB_SELECTION_NOTIFY;
    event.time = req.time;
    event.requestor = req.requestor;
    event.selection = req.selection;
    event.target = req.target;
    const auto key = req.property ? req.property : req.target;
    if (req.selection == clipboard_ && req.target == targets_)
    {
        const xcb_atom_t formats[] = {targets_, utf8_};
        xcb_change_property(Connection(), XCB_PROP_MODE_REPLACE, req.requestor, key, XCB_ATOM_ATOM, 32, 2,
                            formats);
        event.property = key;
    }
    else if (req.selection == clipboard_ && req.target == utf8_)
    {
        xcb_change_property(Connection(), XCB_PROP_MODE_REPLACE, req.requestor, key, utf8_, 8, copied_.size(),
                            copied_.data());
        event.property = key;
    }
    char message[32]{};
    std::memcpy(message, &event, sizeof(event));
    xcb_send_event(Connection(), 0, req.requestor, XCB_EVENT_MASK_NO_EVENT, message);
}

// 页面切换后到达的粘贴结果不能写入下一个输入框。
void NimX11Window::Paste(xcb_selection_notify_event_t& event)
{
    if (event.selection != clipboard_ || event.property != selection_ || event.requestor != id_)
    {
        return;
    }
    auto cookie = xcb_get_property(Connection(), 1, id_, selection_, utf8_, 0, 65536);
    auto* result = xcb_get_property_reply(Connection(), cookie, nullptr);
    if (!result)
    {
        return;
    }
    if (pasteFocus_ == scene_.focusId && result->format == 8 && result->type == utf8_)
    {
        auto* data = static_cast<const char*>(xcb_get_property_value(result));
        scene_.Paste(NimResources::Wide(std::string(data, xcb_get_property_value_length(result))));
    }
    std::free(result);
}
