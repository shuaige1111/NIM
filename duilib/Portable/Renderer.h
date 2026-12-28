#pragma once

#if defined(_WIN32) && defined(UILIB_EXPORTS)
#define WS_RENDER_API __declspec(dllexport)
#elif defined(_WIN32)
#define WS_RENDER_API __declspec(dllimport)
#else
#define WS_RENDER_API
#endif

class WS_RENDER_API WSRenderer final
{
  public:
    enum class Backend
    {
        Skia,
        Cairo,
        GdiPlus,
        Native
    };

    // 启动前设置默认值，窗口创建后在 UI 线程调用。失败时保留原来的后端。
    static bool SetBackend(Backend backend);
    static Backend Current();
    static bool Available(Backend backend);
    static const char* Name();

    // 保留已有调用方式，统一由 SetBackend 处理。
    static bool Select(Backend backend);
    static bool Select(const char* name);
    static void Start();

  private:
    WSRenderer() = delete;
    static Backend Resolve(Backend backend);
};
