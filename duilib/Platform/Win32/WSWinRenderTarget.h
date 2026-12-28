#pragma once
#include "duilib/UIlib.h"
#include "duilib/Platform/RenderTarget.h"

// 工厂对象在整个 UI 生命周期内保持不变，新窗口和控件缓存使用当前后端。
class WSWinRenderFactory final : public ui::RenderFactory_GdiPlus
{
  public:
    static std::unique_ptr<ui::IRenderContext> Create(WSRenderer::Backend backend);
    ui::IRenderContext* CreateRenderContext() override;
};

class WSWinRenderTarget final : private WSRenderTarget
{
  public:
    explicit WSWinRenderTarget(ui::Window& window);
    ~WSWinRenderTarget() override;
    void Apply(std::unique_ptr<ui::IRenderContext>& context);

  private:
    bool PrepareRenderer(WSRenderer::Backend backend) override;
    void FinishRenderer(bool accept) noexcept override;
    static ui::Control* CALLBACK ResetCache(ui::Control* control, LPVOID data);

    ui::Window& window_;
    std::unique_ptr<ui::IRenderContext> candidate_;
    std::unique_ptr<ui::IRenderContext> pending_;
};
