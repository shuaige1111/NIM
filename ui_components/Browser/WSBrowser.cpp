#include "WSCEF.h"
#include "WSBrowserMetadata.h"
#include <cwctype>
#include <stdexcept>

WSBrowser::WSBrowser() : WSWidget(L"WSBrowser"), state_(std::make_shared<WSBrowserState>())
{
}

WSBrowser::~WSBrowser()
{
    state_->Close();
}

bool WSBrowser::Register()
{
    return WSRegistry::Register<WSBrowser>(L"WSBrowser", WSBrowserMetadata::Describe());
}

void WSBrowser::Load()
{
    if (!state_->browser)
    {
        state_->native = Get(L"browsermode") == L"native";
        state_->url = Get(L"url", L"about:blank");
    }
    SetZoom(Number(L"zoomfactor", 1));
}

bool WSBrowser::UpdateProperty(const std::wstring& key, const std::wstring& value)
{
    if (key == L"url")
    {
        LoadURL(value);
    }
    else if (key == L"zoomfactor")
    {
        SetZoom(Number(key, 1));
    }
    else if (key == L"visible" && state_->host)
    {
        if (state_->native)
        {
            state_->NativeBounds(Flag(key, true));
        }
        else
        {
            state_->host->was_hidden(state_->host, !Flag(key, true));
        }
    }
    else if (key == L"browsermode" && !state_->browser)
    {
        state_->native = value == L"native";
    }
    else if (key == L"framerate" && state_->host && !state_->native)
    {
        state_->host->set_windowless_frame_rate(state_->host, std::clamp(Integer(key, 30), 1, 60));
    }
    return true;
}

bool WSBrowser::AcceptsText() const
{
    return !state_->native;
}

void WSBrowser::Arrange(NimRect area, size_t children)
{
    WSWidget::Arrange(area, children);
    state_->Position(area, scale);
}

void WSBrowser::Draw(NimCanvas& canvas)
{
    state_->Position(bounds_, scale);
    state_->Prepare(std::static_pointer_cast<WSBrowser>(shared_from_this()));
    state_->Focus(focused_);
    state_->Render(canvas);
}

bool WSBrowser::Handle(const WSInput& input)
{
    return state_->Input(input);
}

void WSBrowser::LoadURL(const std::wstring& target)
{
    state_->localUrl.clear();
    state_->Navigate(target.empty() ? L"about:blank" : target);
}

void WSBrowser::LoadHTML(const std::wstring& html)
{
    if (!WSBrowserRuntime::Active())
    {
        return;
    }
    auto bytes = CefString(html).ToString();
    auto encoded = WSCefText::Take(cef_base64_encode(bytes.data(), bytes.size()));
    state_->localUrl = L"data:text/html;charset=utf-8;base64," +
                       WSCefText::Take(cef_uriencode(CefString(encoded).GetStruct(), 0));
    state_->Navigate(state_->localUrl);
}

std::wstring WSBrowser::URL() const
{
    return state_->url;
}

bool WSBrowser::Loading() const
{
    return state_->loading;
}

bool WSBrowser::CanGoBack() const
{
    return state_->back;
}

bool WSBrowser::CanGoForward() const
{
    return state_->forward;
}

void WSBrowser::GoBack()
{
    if (state_->browser && state_->back)
    {
        state_->browser->go_back(state_->browser);
    }
}

void WSBrowser::GoForward()
{
    if (state_->browser && state_->forward)
    {
        state_->browser->go_forward(state_->browser);
    }
}

void WSBrowser::Reload()
{
    if (state_->browser)
    {
        state_->browser->reload(state_->browser);
    }
}

void WSBrowser::Stop()
{
    if (state_->browser)
    {
        state_->browser->stop_load(state_->browser);
    }
}

void WSBrowser::SetZoom(double factor)
{
    state_->zoom = std::isfinite(factor) ? std::clamp(factor, 0.25, 5.) : 1.;
    if (state_->host)
    {
        state_->host->set_zoom_level(state_->host, std::log(state_->zoom) / std::log(1.2));
    }
}

void WSBrowser::Download(const std::wstring& url)
{
    if (state_->host && !url.empty())
    {
        state_->host->start_download(state_->host, CefString(url).GetStruct());
    }
}

void WSBrowser::DevTools(bool show)
{
    if (!state_->host)
    {
        return;
    }
    if (!show)
    {
        state_->host->close_dev_tools(state_->host);
        return;
    }
    cef_window_info_t info{};
    info.size = sizeof(info);
    info.bounds = {80, 80, 940, 720};
#ifdef _WIN32
    info.style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
#endif
    cef_browser_settings_t settings{};
    settings.size = sizeof(settings);
    state_->host->show_dev_tools(state_->host, &info, nullptr, &settings, nullptr);
}

void WSBrowser::ExecuteJavaScript(const std::wstring& code)
{
    state_->Script(code);
}

void WSBrowser::OnMessage(std::wstring origin, std::function<void(const std::wstring&)> handler)
{
    if (!origin.empty() && origin.back() != L'/')
    {
        origin += L'/';
    }
    state_->origin = std::move(origin);
    state_->message = std::move(handler);
}

void WSBrowser::PostToPage(const std::wstring& text)
{
    // 文本经 Base64 传递，页面内容中的引号和换行不会变成脚本。
    if (!state_->browser || text.size() > 1024 * 1024)
    {
        return;
    }
    WSCefRef<cef_frame_t> frame(state_->browser->get_main_frame(state_->browser));
    if (!frame || !state_->Allows(WSCefText::Take(frame->get_url(frame))))
    {
        return;
    }
    auto bytes = CefString(text).ToString();
    auto encoded = WSCefText::Take(cef_base64_encode(bytes.data(), bytes.size()));
    state_->Script(L"window.dispatchEvent(new CustomEvent('nimmessage',{detail:new TextDecoder().decode("
                   L"Uint8Array.from(atob('" +
                   encoded + L"'),c=>c.charCodeAt(0)))}));");
}

bool WSBrowserState::Allows(const std::wstring& source) const
{
    if (origin.empty())
    {
        return !localUrl.empty() && source == localUrl;
    }
    cef_urlparts_t parts{};
    parts.size = sizeof(parts);
    bool valid = cef_parse_url(CefString(source).GetStruct(), &parts) != 0;
    auto scheme = WSCefText::Read(&parts.scheme);
    valid = valid && (scheme == L"https" || scheme == L"http") && WSCefText::Read(&parts.origin) == origin;
    for (auto* field : {&parts.spec, &parts.scheme, &parts.username, &parts.password, &parts.host, &parts.port,
                        &parts.origin, &parts.path, &parts.query, &parts.fragment})
    {
        cef_string_clear(field);
    }
    return valid;
}

void WSBrowserState::Navigate(const std::wstring& target)
{
    url = target;
    if (browser && !closed)
    {
        WSCefRef<cef_frame_t> frame(browser->get_main_frame(browser));
        if (frame)
        {
            frame->load_url(frame, CefString(url).GetStruct());
        }
    }
}

void WSBrowserState::Script(const std::wstring& script)
{
    if (browser && !closed && !script.empty())
    {
        WSCefRef<cef_frame_t> frame(browser->get_main_frame(browser));
        if (frame)
        {
            frame->execute_java_script(frame, CefString(script).GetStruct(), nullptr, 0);
        }
    }
}

void WSBrowserState::Changed(const std::wstring& action, const std::wstring& value, int index)
{
    if (!closed)
    {
        dispatcher.Post(
            [weak = widget, action, value, index]
            {
                if (auto control = weak.lock(); control && !control->state_->closed)
                {
                    control->Publish({action, index, -1, value});
                }
            });
    }
}

void WSBrowserState::Prepare(const std::shared_ptr<WSBrowser>& control)
{
    if (!control->window || area.w <= 0 || area.h <= 0 || browser || closed || pending ||
        !WSBrowserRuntime::Active())
    {
        return;
    }
    auto parent = WSWindow::FromHandle(control->window);
    if (!parent)
    {
        return;
    }
    owner = control->window;
    widget = control;
    dispatcher = parent->Dispatcher();
    pending = true;
    parent->OnClosed(
        [weak = weak_from_this()]
        {
            if (auto self = weak.lock())
            {
                self->Close();
            }
        });
    WSCefLoop::Current().Attach(dispatcher);
    // 离开宿主绘制栈以后再创建浏览器，避免初始化回调重入绘制。
    parent->Post(
        [weak = weak_from_this()](WSWindow&)
        {
            if (auto self = weak.lock())
            {
                self->Create();
            }
        });
}

void WSBrowserState::Create()
{
    auto& loop = WSCefLoop::Current();
    auto control = widget.lock();
    if (closed || !control || !WSBrowserRuntime::Active() || !WSWindow::FromHandle(owner))
    {
        return;
    }
    if (!loop.initialized)
    {
        dispatcher.After(std::chrono::milliseconds(12),
                         [weak = weak_from_this()]
                         {
                             if (auto self = weak.lock())
                             {
                                 self->Create();
                             }
                         });
        return;
    }
    cef_window_info_t info{};
    info.size = sizeof(info);
    info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
    info.windowless_rendering_enabled = !native;
    auto rect = WSScreen{{}, scale}.ToPixels(area);
    info.bounds = {rect.x, rect.y, rect.w, rect.h};
#ifdef _WIN32
    info.parent_window = reinterpret_cast<HWND>(owner);
    if (native)
    {
        info.style = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
    }
#else
    info.parent_window = owner;
#endif
    cef_browser_settings_t settings{};
    settings.size = sizeof(settings);
    settings.windowless_frame_rate = std::clamp(control->Integer(L"framerate", 30), 1, 60);
    auto startup = url;
    browser.Reset(cef_browser_host_create_browser_sync(&info, Client(), CefString(startup).GetStruct(),
                                                       &settings, nullptr, nullptr));
    pending = false;
    if (!browser)
    {
        if (auto page = widget.lock())
        {
            page->Publish({L"error", -1, -1, L"Could not create browser"});
        }
        closed = true;
        Repaint();
        return;
    }
    id = browser->get_identifier(browser);
    host.Reset(browser->get_host(browser));
    loop.browsers[id] = shared_from_this();
    control->SetZoom(zoom);
    if (native)
    {
        NativeBounds(true);
    }
    else
    {
        host->was_resized(host);
    }
    Focus(WSWidget::Focused(owner) == control);
    Changed(L"created");
}

void WSBrowserState::Close()
{
    if (!closed)
    {
        closed = true;
        if (host)
        {
            host->close_dev_tools(host);
            host->close_browser(host, 1);
        }
    }
}
