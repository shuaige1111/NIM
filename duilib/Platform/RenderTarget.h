#pragma once
#include "duilib/Portable/Renderer.h"
#include <thread>

// 一个目标对应一个平台窗口。新画布先留在各自的窗口里，所有窗口就绪后再提交。
class WSRenderTarget
{
  public:
    WSRenderTarget(const WSRenderTarget&) = delete;
    WSRenderTarget& operator=(const WSRenderTarget&) = delete;

  protected:
    WSRenderTarget() = default;
    virtual ~WSRenderTarget();
    void AttachRenderer();
    void DetachRenderer();

  private:
    friend class WSRenderer;
    virtual bool PrepareRenderer(WSRenderer::Backend backend) = 0;
    virtual void FinishRenderer(bool accept) noexcept = 0;
    std::thread::id owner_;
};
