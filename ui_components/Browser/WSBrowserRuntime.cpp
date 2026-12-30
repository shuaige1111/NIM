#include "WSCEF.h"
#include <filesystem>
#include <cstdlib>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

class WSCefProcess final
{
  public:
    // CEF 按根目录锁定浏览器进程。不同应用只共享运行文件，不共享进程锁。
    static std::filesystem::path Root(const std::filesystem::path& executable)
    {
        std::filesystem::path base;
#ifdef _WIN32
        if (auto local = _wgetenv(L"LOCALAPPDATA"))
        {
            base = local;
        }
#else
        if (auto cache = std::getenv("XDG_CACHE_HOME"))
        {
            base = cache;
        }
        if (!base.is_absolute())
        {
            if (auto home = std::getenv("HOME"))
            {
                base = std::filesystem::path(home) / ".cache";
            }
        }
#endif
        if (!base.is_absolute())
        {
            return {};
        }
        return base / "NIM" / executable.stem() / "CEF";
    }

    // 每个渲染进程只提供一个消息入口，宿主在浏览器进程复核来源和主框架。
    static int CEF_CALLBACK Send(cef_v8_handler_t*, const cef_string_t*, cef_v8_value_t* object, size_t count,
                                 cef_v8_value_t* const* args, cef_v8_value_t** result, cef_string_t*)
    {
        WSCefRef<cef_v8_value_t> receiver(object);
        if (count != 1)
        {
            for (size_t i = 0; i < count; ++i)
            {
                WSCefRef<cef_v8_value_t> unused(args[i]);
            }
            return 0;
        }
        WSCefRef<cef_v8_value_t> value(args[0]);
        WSCefRef<cef_v8_context_t> context(cef_v8_context_get_current_context());
        if (!context || !value || !value->is_string(value))
        {
            return 0;
        }
        WSCefRef<cef_frame_t> frame(context->get_frame(context));
        CefString text;
        text.AttachToUserFree(value->get_string_value(value));
        if (!frame || !frame->is_main(frame) || text.length() > 1024 * 1024)
        {
            return 0;
        }
        WSCefRef<cef_process_message_t> packet(
            cef_process_message_create(CefString("nim.message").GetStruct()));
        WSCefRef<cef_list_value_t> data(packet->get_argument_list(packet));
        data->set_size(data, 1);
        data->set_string(data, 0, text.GetStruct());
        frame->send_process_message(frame, PID_BROWSER, packet.Take());
        *result = cef_v8_value_create_bool(1);
        return 1;
    }
    static void CEF_CALLBACK Context(cef_render_process_handler_t*, cef_browser_t* browser, cef_frame_t* frame,
                                     cef_v8_context_t* context)
    {
        WSCefRef<cef_browser_t> owner(browser);
        WSCefRef<cef_frame_t> page(frame);
        WSCefRef<cef_v8_context_t> js(context);
        if (!frame->is_main(frame))
        {
            return;
        }
        WSCefRef<cef_v8_value_t> global(js->get_global(js));
        auto callback = new WSCefHandler<cef_v8_handler_t>();
        callback->execute = Send;
        CefString name("nimPostMessage");
        auto function = cef_v8_value_create_function(name.GetStruct(), callback);
        global->set_value_bykey(global, name.GetStruct(), function, V8_PROPERTY_ATTRIBUTE_READONLY);
    }
    static cef_render_process_handler_t* CEF_CALLBACK Render(cef_app_t*)
    {
        auto handler = new WSCefHandler<cef_render_process_handler_t>();
        handler->on_context_created = Context;
        return handler;
    }
    static void CEF_CALLBACK Ready(cef_browser_process_handler_t*)
    {
        WSCefLoop::Current().initialized = true;
    }
    static void CEF_CALLBACK Schedule(cef_browser_process_handler_t*, int64_t delay)
    {
        WSCefLoop::Current().Schedule(delay);
    }
    static cef_browser_process_handler_t* CEF_CALLBACK Process(cef_app_t*)
    {
        auto handler = new WSCefHandler<cef_browser_process_handler_t>();
        handler->on_context_initialized = Ready;
        handler->on_schedule_message_pump_work = Schedule;
        return handler;
    }
};

cef_app_t* WSCefLoop::App()
{
    auto app = new WSCefHandler<cef_app_t>();
    app->get_render_process_handler = WSCefProcess::Render;
    app->get_browser_process_handler = WSCefProcess::Process;
    return app;
}

WSCefLoop& WSCefLoop::Current()
{
    static WSCefLoop loop;
    return loop;
}

void WSCefLoop::Pump()
{
    if (running && !pumping)
    {
        pumping = true;
        cef_do_message_loop_work();
        pumping = false;
    }
}

// CEF 可能从工作线程发来唤醒请求。仅在 UI 线程执行，并合并同一轮立即任务。
void WSCefLoop::Schedule(int64_t delay)
{
    std::lock_guard<std::mutex> guard(scheduling);
    if (!attached || immediate)
    {
        return;
    }
    immediate = delay <= 0;
    auto token = ++wakeup;
    if (!queue.After(std::chrono::milliseconds(std::clamp<int64_t>(delay, 0, 2147483647)),
                     [this, token]
                     {
                         {
                             std::lock_guard<std::mutex> lock(scheduling);
                             if (!attached || token != wakeup)
                             {
                                 return;
                             }
                             immediate = false;
                         }
                         Pump();
                     }))
    {
        immediate = false;
    }
}

void WSCefLoop::Attach(const WSDispatcher& dispatcher)
{
    if (!timer.Connected() && running && !closing)
    {
        {
            std::lock_guard<std::mutex> lock(scheduling);
            queue = dispatcher;
            attached = true;
        }
        Schedule(0);
        // 系统模态循环可能吞掉一次唤醒，保留低频兜底调度。
        timer = dispatcher.Repeat(std::chrono::milliseconds(100),
                                  [this]
                                  {
                                      Pump();
                                  });
    }
}

void WSCefLoop::Stop()
{
    closing = true;
    {
        std::lock_guard<std::mutex> lock(scheduling);
        attached = false;
        ++wakeup;
        queue = {};
    }
    timer.Disconnect();
    // CloseBrowser 可能异步返回，必须等到最后一次 OnBeforeClose 后才能释放 CEF。
    auto open = browsers;
    for (auto& entry : open)
    {
        entry.second->Close();
    }
    while (!browsers.empty())
    {
        Pump();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    open.clear();
    cef_shutdown();
    running = false;
}

bool WSBrowserRuntime::Active()
{
    auto& loop = WSCefLoop::Current();
    return loop.running && !loop.closing;
}

int WSBrowserRuntime::Run(int argc, char** argv, const std::function<int()>& application, void* sandbox)
{
    auto& loop = WSCefLoop::Current();
    if (loop.running || loop.closing || !application)
    {
        return 1;
    }
#ifdef _WIN32
    std::wstring path(32768, L'\0');
    auto count = ::GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (!sandbox || !count || count >= path.size())
    {
        return 1;
    }
    path.resize(count);
    auto executable = std::filesystem::path(path);
    auto directory = executable.parent_path() / L"cef";
    if (!::LoadLibraryExW((directory / L"libcef.dll").c_str(), nullptr,
                          LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32))
    {
        return 1;
    }
    cef_main_args_t args{::GetModuleHandleW(nullptr)};
#else
    auto executable = std::filesystem::read_symlink("/proc/self/exe");
    auto directory = executable.parent_path() / "cef";
    cef_main_args_t args{argc, argv};
#endif
    const char* hash = cef_api_hash(CEF_API_VERSION, 0);
    if (!hash || std::strcmp(hash, CEF_API_HASH_PLATFORM) != 0)
    {
        std::cerr << "NIM CEF API mismatch\n";
        return 1;
    }
    int subprocess = cef_execute_process(&args, WSCefLoop::App(), sandbox);
    if (subprocess >= 0)
    {
        return subprocess;
    }
    cef_settings_t settings{};
    settings.size = sizeof(settings);
    settings.windowless_rendering_enabled = 1;
    settings.external_message_pump = 1;
    settings.command_line_args_disabled = 1;
    auto root = WSCefProcess::Root(executable);
    CefString cache(root.native());
    if (!root.empty())
    {
        settings.root_cache_path = *cache.GetStruct();
    }
    CefString resources(directory.native());
    CefString locales((directory / "locales").native());
    settings.resources_dir_path = *resources.GetStruct();
    settings.locales_dir_path = *locales.GetStruct();
    if (!cef_initialize(&args, &settings, WSCefLoop::App(), sandbox))
    {
        return cef_get_exit_code();
    }
    loop.running = true;
    try
    {
        int result = 1;
        if (WSBrowser::Register())
        {
            result = application();
        }
        loop.Stop();
        return result;
    }
    catch (...)
    {
        loop.Stop();
        throw;
    }
}
