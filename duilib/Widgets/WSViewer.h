#pragma once
#include "WSWidget.h"

class WS_UI_API WSViewer : public WSWidget
{
  public:
    struct WSImage
    {
        int width = 0, height = 0;
        std::vector<uint32_t> pixels;
        std::wstring caption;
    };
    void Images(std::vector<WSImage> images);
    std::function<void(NimCanvas&, NimRect)> render;
    std::function<bool(const WSInput&)> input;
    std::function<void(NimCanvas&, NimRect)> overlay;
    void Reset();

  protected:
    explicit WSViewer(const std::wstring& type) : WSWidget(type)
    {
    }
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;

  private:
    struct WSTransform
    {
        double zoom = 1, x = 0, y = 0;
    };
    std::vector<WSImage> frames_;
    std::vector<WSTransform> transforms_;
    int drag_ = -1, x_ = 0, y_ = 0;
    NimRect Panel(int index) const;
    int Panels() const;
    int Id(int i) const
    {
        return Flag(L"linked", true) ? 0 : i;
    }
};

class WS_UI_API WSImageViewer final : public WSViewer
{
  public:
    WSImageViewer() : WSViewer(L"WSImageViewer")
    {
    }
};

class WS_UI_API WSImageGallery final : public WSViewer
{
  public:
    WSImageGallery() : WSViewer(L"WSImageGallery")
    {
    }
};

class WS_UI_API WSRenderView final : public WSViewer
{
  public:
    WSRenderView() : WSViewer(L"WSRenderView")
    {
    }
    // 自绘内容按需参与宿主的帧调度，静态视图没有额外的定时唤醒。
    std::function<bool()> needsFrame;
    std::function<bool(WSClock::time_point)> advance;
    std::function<bool()> acceptsText;
    std::function<bool()> acceptsPaste;
    bool CanPaste() const override
    {
        return acceptsPaste ? acceptsPaste() : AcceptsText();
    }
    bool Animated() const override
    {
        return needsFrame && needsFrame();
    }
    bool Tick(WSClock::time_point now) override
    {
        return advance && advance(now);
    }
    bool AcceptsText() const override
    {
        return acceptsText && acceptsText();
    }
};
