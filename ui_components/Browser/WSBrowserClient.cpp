#include "WSCEF.h"

class WSBrowserCallbacks final
{
  public:
    static void CEF_CALLBACK BeforeClose(cef_life_span_handler_t* self, cef_browser_t* value)
    {
        WSCefRef<cef_browser_t> browser(value);
        auto state = WSCefHandler<cef_life_span_handler_t>::Owner(self);
        if (state && value->get_identifier(value) == state->id)
        {
            state->closed = true;
            state->host.Reset();
            state->browser.Reset();
            WSCefLoop::Current().browsers.erase(state->id);
        }
    }
    static int CEF_CALLBACK Popup(cef_life_span_handler_t* self, cef_browser_t* value, cef_frame_t* frame, int,
                                  const cef_string_t* target, const cef_string_t*,
                                  cef_window_open_disposition_t, int, const cef_popup_features_t*,
                                  cef_window_info_t*, cef_client_t**, cef_browser_settings_t*,
                                  cef_dictionary_value_t**, int*)
    {
        WSCefRef<cef_browser_t> browser(value);
        WSCefRef<cef_frame_t> source(frame);
        if (auto state = WSCefHandler<cef_life_span_handler_t>::Owner(self))
        {
            state->Changed(L"popup", WSCefText::Read(target));
        }
        return 1;
    }
    static cef_life_span_handler_t* CEF_CALLBACK Life(cef_client_t* client)
    {
        auto handler = new WSCefHandler<cef_life_span_handler_t>(WSCefHandler<cef_client_t>::Owner(client));
        handler->on_before_close = BeforeClose;
        handler->on_before_popup = Popup;
        return handler;
    }
    static void CEF_CALLBACK Loading(cef_load_handler_t* self, cef_browser_t* value, int loading, int back,
                                     int forward)
    {
        WSCefRef<cef_browser_t> browser(value);
        if (auto state = WSCefHandler<cef_load_handler_t>::Owner(self))
        {
            state->loading = loading;
            state->back = back;
            state->forward = forward;
            state->Changed(L"loading", {}, loading);
        }
    }
    static void CEF_CALLBACK Loaded(cef_load_handler_t* self, cef_browser_t* value, cef_frame_t* page,
                                    int status)
    {
        WSCefRef<cef_browser_t> browser(value);
        WSCefRef<cef_frame_t> frame(page);
        if (auto state = WSCefHandler<cef_load_handler_t>::Owner(self); state && frame->is_main(frame))
        {
            state->Changed(L"loaded", state->url, status);
        }
    }
    static void CEF_CALLBACK Error(cef_load_handler_t* self, cef_browser_t* value, cef_frame_t* page,
                                   cef_errorcode_t code, const cef_string_t* message, const cef_string_t*)
    {
        WSCefRef<cef_browser_t> browser(value);
        WSCefRef<cef_frame_t> frame(page);
        if (auto state = WSCefHandler<cef_load_handler_t>::Owner(self);
            state && frame->is_main(frame) && code != ERR_ABORTED)
        {
            state->Changed(L"error", WSCefText::Read(message), int(code));
        }
    }
    static cef_load_handler_t* CEF_CALLBACK Load(cef_client_t* client)
    {
        auto handler = new WSCefHandler<cef_load_handler_t>(WSCefHandler<cef_client_t>::Owner(client));
        handler->on_loading_state_change = Loading;
        handler->on_load_end = Loaded;
        handler->on_load_error = Error;
        return handler;
    }
    static void CEF_CALLBACK Address(cef_display_handler_t* self, cef_browser_t* value, cef_frame_t* page,
                                     const cef_string_t* url)
    {
        WSCefRef<cef_browser_t> browser(value);
        WSCefRef<cef_frame_t> frame(page);
        if (auto state = WSCefHandler<cef_display_handler_t>::Owner(self); state && frame->is_main(frame))
        {
            state->url = WSCefText::Read(url);
            state->Changed(L"address", state->url);
        }
    }
    static void CEF_CALLBACK Title(cef_display_handler_t* self, cef_browser_t* value, const cef_string_t* title)
    {
        WSCefRef<cef_browser_t> browser(value);
        if (auto state = WSCefHandler<cef_display_handler_t>::Owner(self))
        {
            state->Changed(L"title", WSCefText::Read(title));
        }
    }
    static cef_display_handler_t* CEF_CALLBACK Display(cef_client_t* client)
    {
        auto handler = new WSCefHandler<cef_display_handler_t>(WSCefHandler<cef_client_t>::Owner(client));
        handler->on_address_change = Address;
        handler->on_title_change = Title;
        return handler;
    }
    static int CEF_CALLBACK CanDownload(cef_download_handler_t*, cef_browser_t* value, const cef_string_t*,
                                        const cef_string_t*)
    {
        WSCefRef<cef_browser_t> browser(value);
        return 1;
    }
    static int CEF_CALLBACK StartDownload(cef_download_handler_t*, cef_browser_t* value,
                                          cef_download_item_t* info, const cef_string_t*,
                                          cef_before_download_callback_t* callback)
    {
        WSCefRef<cef_browser_t> browser(value);
        WSCefRef<cef_download_item_t> item(info);
        WSCefRef<cef_before_download_callback_t> save(callback);
        // 目的地始终由用户在系统保存对话框中决定。
        save->cont(save, nullptr, 1);
        return 1;
    }
    static void CEF_CALLBACK Progress(cef_download_handler_t* self, cef_browser_t* value,
                                      cef_download_item_t* info, cef_download_item_callback_t* callback)
    {
        WSCefRef<cef_browser_t> browser(value);
        WSCefRef<cef_download_item_t> item(info);
        WSCefRef<cef_download_item_callback_t> action(callback);
        if (auto state = WSCefHandler<cef_download_handler_t>::Owner(self))
        {
            state->Changed(L"download", WSCefText::Take(item->get_full_path(item)),
                           item->get_percent_complete(item));
        }
    }
    static cef_download_handler_t* CEF_CALLBACK Download(cef_client_t* client)
    {
        auto handler = new WSCefHandler<cef_download_handler_t>(WSCefHandler<cef_client_t>::Owner(client));
        handler->can_download = CanDownload;
        handler->on_before_download = StartDownload;
        handler->on_download_updated = Progress;
        return handler;
    }
    static int CEF_CALLBACK Message(cef_client_t* self, cef_browser_t* value, cef_frame_t* source,
                                    cef_process_id_t process, cef_process_message_t* request)
    {
        WSCefRef<cef_browser_t> browser(value);
        WSCefRef<cef_frame_t> frame(source);
        WSCefRef<cef_process_message_t> packet(request);
        auto state = WSCefHandler<cef_client_t>::Owner(self);
        if (!state || !state->message || process != PID_RENDERER || !source->is_main(source) ||
            WSCefText::Take(packet->get_name(packet)) != L"nim.message")
        {
            return 0;
        }
        auto url = WSCefText::Take(frame->get_url(frame));
        if (!state->Allows(url))
        {
            return 0;
        }
        WSCefRef<cef_list_value_t> data(packet->get_argument_list(packet));
        if (!data || data->get_size(data) != 1 || data->get_type(data, 0) != VTYPE_STRING)
        {
            return 0;
        }
        auto text = WSCefText::Take(data->get_string(data, 0));
        if (text.size() > 1024 * 1024)
        {
            return 0;
        }
        state->dispatcher.Post(
            [weak = state->weak_from_this(), text, url]
            {
                if (auto page = weak.lock();
                    page && !page->closed && page->message && page->url == url && page->Allows(url))
                {
                    auto handler = page->message;
                    handler(text);
                    page->Changed(L"message", text);
                }
            });
        return 1;
    }
};

cef_client_t* WSBrowserState::Client()
{
    auto client = new WSCefHandler<cef_client_t>(weak_from_this());
    client->get_life_span_handler = WSBrowserCallbacks::Life;
    client->get_load_handler = WSBrowserCallbacks::Load;
    client->get_display_handler = WSBrowserCallbacks::Display;
    client->get_download_handler = WSBrowserCallbacks::Download;
    client->on_process_message_received = WSBrowserCallbacks::Message;
    if (!native)
    {
        client->get_render_handler = Renderer;
    }
    return client;
}
