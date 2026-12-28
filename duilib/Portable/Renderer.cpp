#include "Renderer.h"
#include "duilib/Platform/RenderTarget.h"
#ifdef NIM_WITH_SKIA
#include "duilib/Platform/Skia/Surface.h"
#endif
#include "core/NimLog.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

class WSRenderSettings final
{
  public:
    static WSRenderSettings& Instance()
    {
        static WSRenderSettings settings;
        return settings;
    }

    std::mutex lock;
    std::vector<WSRenderTarget*> windows;
#ifdef NIM_WITH_SKIA
    std::atomic<WSRenderer::Backend> backend{WSRenderer::Backend::Skia};
#else
    std::atomic<WSRenderer::Backend> backend{WSRenderer::Backend::Native};
#endif
};

void WSRenderTarget::AttachRenderer()
{
    auto& state = WSRenderSettings::Instance();
    std::lock_guard guard(state.lock);
    if (owner_ == std::thread::id{})
    {
        state.windows.push_back(this);
        owner_ = std::this_thread::get_id();
    }
}

void WSRenderTarget::DetachRenderer()
{
    if (owner_ == std::thread::id{})
    {
        return;
    }
    auto& state = WSRenderSettings::Instance();
    std::lock_guard guard(state.lock);
    auto& windows = state.windows;
    windows.erase(std::remove(windows.begin(), windows.end(), this), windows.end());
    owner_ = {};
}

WSRenderTarget::~WSRenderTarget()
{
    DetachRenderer();
}

WSRenderer::Backend WSRenderer::Resolve(Backend backend)
{
    if (backend != Backend::Native)
    {
        return backend;
    }
#ifdef _WIN32
    return Backend::GdiPlus;
#else
    return Backend::Cairo;
#endif
}

bool WSRenderer::Available(Backend backend)
{
#ifdef NIM_WITH_SKIA
    if (backend == Backend::Skia)
    {
        return WSSkiaSurface::TextReady();
    }
#endif
    return Resolve(backend) == Resolve(Backend::Native);
}

// 切换时不销毁窗口。预分配失败就释放本次候选画布，已提交的画布仍然有效。
bool WSRenderer::SetBackend(Backend backend)
{
    if (!Available(backend))
    {
        return false;
    }
    auto& state = WSRenderSettings::Instance();
    backend = Resolve(backend);
    bool ready = true;
    {
        std::lock_guard guard(state.lock);
        if (Current() == backend)
        {
            return true;
        }
        for (auto* window : state.windows)
        {
            if (window->owner_ != std::this_thread::get_id())
            {
                return false;
            }
        }

        try
        {
            for (auto* window : state.windows)
            {
                if (!window->PrepareRenderer(backend))
                {
                    ready = false;
                    break;
                }
            }
        }
        catch (const std::exception&)
        {
            ready = false;
        }
        if (ready)
        {
            state.backend.store(backend);
        }
        for (auto* window : state.windows)
        {
            window->FinishRenderer(ready);
        }
    }
    if (ready)
    {
        NimLog::Info(std::string("ui.renderer=") + Name());
    }
    else
    {
        NimLog::Warn("ui.renderer.change_failed");
    }
    return ready;
}

bool WSRenderer::Select(Backend backend)
{
    return SetBackend(backend);
}

bool WSRenderer::Select(const char* name)
{
    if (!name)
    {
        return false;
    }
    if (!std::strcmp(name, "skia"))
    {
        return SetBackend(Backend::Skia);
    }
    if (!std::strcmp(name, "native"))
    {
        return SetBackend(Backend::Native);
    }
    if (!std::strcmp(name, "cairo"))
    {
        return SetBackend(Backend::Cairo);
    }
    if (!std::strcmp(name, "gdiplus") || !std::strcmp(name, "gdi+"))
    {
        return SetBackend(Backend::GdiPlus);
    }
    return false;
}

WSRenderer::Backend WSRenderer::Current()
{
    return Resolve(WSRenderSettings::Instance().backend.load());
}

const char* WSRenderer::Name()
{
    const auto current = Current();
    return current == Backend::Skia ? "skia" : current == Backend::Cairo ? "cairo" : "gdiplus";
}

void WSRenderer::Start()
{
    static std::once_flag startup;
    std::call_once(startup,
                   []
                   {
                       // 先确认文字服务可用，避免窗口实际由原生后端绘制却显示为 Skia。
                       if (Current() == Backend::Skia && !Available(Backend::Skia))
                       {
                           WSRenderSettings::Instance().backend.store(Resolve(Backend::Native));
                           NimLog::Warn("ui.skia.text_unavailable");
                       }
                       NimLog::Info(std::string("ui.renderer=") + Name());
                   });
}
