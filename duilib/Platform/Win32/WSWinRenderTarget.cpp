#include "StdAfx.h"
#include "WSWinRenderTarget.h"
#ifdef NIM_WITH_SKIA
#include "duilib/Platform/Skia/Win32Context.h"
#endif

std::unique_ptr<ui::IRenderContext> WSWinRenderFactory::Create(WSRenderer::Backend backend)
{
#ifdef NIM_WITH_SKIA
    if (backend == WSRenderer::Backend::Skia)
    {
        return std::make_unique<WSWinSkiaContext>();
    }
#endif
    if (backend == WSRenderer::Backend::GdiPlus)
    {
        return std::make_unique<ui::RenderContext_GdiPlus>();
    }
    return {};
}

ui::IRenderContext* WSWinRenderFactory::CreateRenderContext()
{
    return Create(WSRenderer::Current()).release();
}

WSWinRenderTarget::WSWinRenderTarget(ui::Window& window) : window_(window)
{
    AttachRenderer();
}

WSWinRenderTarget::~WSWinRenderTarget()
{
    DetachRenderer();
}

// 先分配同尺寸后缓冲。原来的窗口、控件树以及绘图上下文仍由窗口持有。
bool WSWinRenderTarget::PrepareRenderer(WSRenderer::Backend backend)
{
    candidate_ = WSWinRenderFactory::Create(backend);
    if (!candidate_ || !candidate_->GetDC())
    {
        return false;
    }
    auto* previous = window_.GetRenderContext();
    const int width = previous ? previous->GetWidth() : 0;
    const int height = previous ? previous->GetHeight() : 0;
    if (width > 0 && height > 0)
    {
        if (!candidate_->Resize(width, height) || !candidate_->GetBits())
        {
            return false;
        }
        candidate_->SetRenderTransparent(previous->IsRenderTransparent());
#ifdef NIM_WITH_SKIA
        if (auto* skia = dynamic_cast<WSWinSkiaContext*>(candidate_.get()))
        {
            return skia->Ready();
        }
#endif
    }
    return true;
}

void WSWinRenderTarget::FinishRenderer(bool accept) noexcept
{
    if (!accept)
    {
        candidate_.reset();
        return;
    }
    pending_ = std::move(candidate_);
    auto hwnd = window_.GetHWND();
    ::InvalidateRect(hwnd, nullptr, FALSE);
    // 分层窗口的无效区域不会自动触发绘制。
    ::PostMessageW(hwnd, WM_PAINT, 0, 0);
}

ui::Control* CALLBACK WSWinRenderTarget::ResetCache(ui::Control* control, LPVOID)
{
    control->ClearRenderContext();
    control->SetCacheDirty(true);
    control->SetReEstimateSize(true);
    return nullptr;
}

// 在下一次绘制开始时替换画布，避免控件回调释放正在使用的 DC。
void WSWinRenderTarget::Apply(std::unique_ptr<ui::IRenderContext>& context)
{
    if (!pending_)
    {
        return;
    }
    context = std::move(pending_);
    if (auto* root = window_.GetRoot())
    {
        root->FindControl(&ResetCache, nullptr, UIFIND_ALL);
        root->Arrange();
    }
    ::InvalidateRect(window_.GetHWND(), nullptr, FALSE);
}
