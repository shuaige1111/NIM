#include "X11Window.h"
#include <charconv>
#include <cstdlib>
#include <sstream>

void NimX11Window::EnableDrops()
{
    dragEnter_ = Atom("XdndEnter");
    dragLeave_ = Atom("XdndLeave");
    dragPosition_ = Atom("XdndPosition");
    dragDrop_ = Atom("XdndDrop");
    dragSelection_ = Atom("XdndSelection");
    uriList_ = Atom("text/uri-list");
    dropData_ = Atom("NIM_WS_FILES");
    uint32_t version = 5;
    xcb_change_property(Connection(), XCB_PROP_MODE_REPLACE, id_, Atom("XdndAware"), XCB_ATOM_ATOM, 32, 1,
                        &version);
}

void NimX11Window::ReplyDrag(bool done, bool accepted)
{
    if (!dragSource_)
    {
        return;
    }
    xcb_client_message_event_t reply{};
    reply.response_type = XCB_CLIENT_MESSAGE;
    reply.format = 32;
    reply.window = dragSource_;
    reply.type = Atom(done ? "XdndFinished" : "XdndStatus");
    reply.data.data32[0] = id_;
    reply.data.data32[1] = (done ? 0u : 2u) | (accepted ? 1u : 0u);
    if (accepted)
    {
        reply.data.data32[done ? 2 : 4] = Atom("XdndActionCopy");
    }
    xcb_send_event(Connection(), 0, dragSource_, 0, reinterpret_cast<char*>(&reply));
    if (done)
    {
        dropTarget_.reset();
        dragSource_ = 0;
    }
}

bool NimX11Window::DragEvent(const xcb_client_message_event_t& event)
{
    if (event.format != 32 || event.window != id_)
    {
        return false;
    }
    const auto& data = event.data.data32;
    if (event.type == dragEnter_)
    {
        dragSource_ = data[0];
        dropTarget_.reset();
        supportsFiles_ = false;
        if (data[1] & 1)
        {
            auto req =
                xcb_get_property(Connection(), 0, dragSource_, Atom("XdndTypeList"), XCB_ATOM_ATOM, 0, 256);
            auto* reply = xcb_get_property_reply(Connection(), req, nullptr);
            if (reply && reply->format == 32)
            {
                auto* types = static_cast<xcb_atom_t*>(xcb_get_property_value(reply));
                for (uint32_t i = 0; i < reply->value_len; ++i)
                {
                    if (types[i] == uriList_)
                    {
                        supportsFiles_ = true;
                    }
                }
            }
            std::free(reply);
        }
        else
        {
            supportsFiles_ = data[2] == uriList_ || data[3] == uriList_ || data[4] == uriList_;
        }
        return true;
    }
    if (!dragSource_ || data[0] != dragSource_)
    {
        return false;
    }
    if (event.type == dragLeave_)
    {
        dragSource_ = 0;
        dropTarget_.reset();
        return true;
    }
    if (event.type == dragPosition_)
    {
        dropTarget_.reset();
        auto cookie = xcb_translate_coordinates(Connection(), screen_->root, id_, int16_t(data[2] >> 16),
                                                int16_t(data[2]));
        auto* pos = xcb_translate_coordinates_reply(Connection(), cookie, nullptr);
        auto* root = scene_.dialog ? scene_.dialog.get() : scene_.root.get();
        if (pos && root && supportsFiles_)
        {
            dropX_ = LogicalCoordinate(pos->dst_x);
            dropY_ = LogicalCoordinate(pos->dst_y);
            auto* node = root->Hit(dropX_, dropY_);
            if (node && node->enabled && node->widget && node->widget->AcceptsFiles())
            {
                dropTarget_ = node->widget;
            }
        }
        std::free(pos);
        ReplyDrag(false, !dropTarget_.expired());
        return true;
    }
    if (event.type != dragDrop_)
    {
        return false;
    }
    if (dropTarget_.expired())
    {
        ReplyDrag(true, false);
    }
    else
    {
        xcb_convert_selection(Connection(), id_, dragSelection_, uriList_, dropData_, data[2]);
    }
    return true;
}

// 只接收本地文件。逐条解码，拒绝嵌入换行、空字符和不完整的 URI。
void NimX11Window::DropData(const xcb_selection_notify_event_t& event)
{
    auto target = dropTarget_.lock();
    if (!target || event.property != dropData_ || event.target != uriList_)
    {
        ReplyDrag(true, false);
        return;
    }
    auto request = xcb_get_property(Connection(), 1, id_, dropData_, uriList_, 0, 262144);
    std::unique_ptr<xcb_get_property_reply_t, decltype(&std::free)> reply(
        xcb_get_property_reply(Connection(), request, nullptr), std::free);
    if (!reply || reply->format != 8 || reply->bytes_after || reply->type != uriList_)
    {
        ReplyDrag(true, false);
        return;
    }
    std::istringstream entries(
        std::string(static_cast<const char*>(xcb_get_property_value(reply.get())), reply->value_len));
    WSInput input{WSInput::Type::Drop, dropX_, dropY_};
    for (std::string s; std::getline(entries, s);)
    {
        if (!s.empty() && s.back() == '\r')
        {
            s.pop_back();
        }
        if (s.rfind("file://localhost/", 0) == 0)
        {
            s.erase(0, 16);
        }
        else if (s.rfind("file:///", 0) == 0)
        {
            s.erase(0, 7);
        }
        else
        {
            continue;
        }
        std::string path;
        bool valid = true;
        for (size_t i = 0; i < s.size(); ++i)
        {
            unsigned int c = static_cast<unsigned char>(s[i]);
            if (c == '%')
            {
                if (i + 2 >= s.size())
                {
                    valid = false;
                    break;
                }
                auto* end = s.data() + i + 3;
                auto result = std::from_chars(s.data() + i + 1, end, c, 16);
                if (result.ec != std::errc{} || result.ptr != end)
                {
                    valid = false;
                    break;
                }
                i += 2;
            }
            if (c < 32)
            {
                valid = false;
                break;
            }
            path.push_back(char(c));
        }
        if (valid)
        {
            try
            {
                input.text += NimResources::Wide(path) + L"\n";
            }
            catch (const std::exception&)
            {
                continue;
            }
        }
    }
    ReplyDrag(true, !input.text.empty());
    if (!input.text.empty())
    {
        target->Input(std::move(input));
    }
}
