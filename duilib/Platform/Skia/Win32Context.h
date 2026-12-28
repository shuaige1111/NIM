#pragma once
#include "duilib/UIlib.h"
#include "Canvas.h"

// 复用原有窗口的 DIB 和系统剪裁，Skia 直接绘制到相同的像素缓冲。
class WSWinSkiaContext final : public ui::RenderContext_GdiPlus
{
  public:
    bool Resize(int width, int height, bool topDown = true) override;
    HBITMAP DetachBitmap() override;
    std::unique_ptr<ui::IRenderContext> Clone() override;
    WSSkiaCanvas* Begin(float scale = 1);
    bool Ready() const
    {
        return attached_;
    }

    using ui::RenderContext_GdiPlus::DrawColor;
    void DrawColor(const ui::UiRect& rect, DWORD color, BYTE alpha) override;
    void DrawLine(const ui::UiRect& rect, int width, DWORD color) override;
    void DrawLine(const ui::IPen* pen, int x1, int y1, int x2, int y2) override;
    void DrawBezier(const ui::IPen* pen, int x1, int y1, int x2, int y2, int x3, int y3, int x4,
                    int y4) override;
    void DrawRect(const ui::UiRect& rect, int width, DWORD color) override;
    void DrawRoundRect(const ui::UiRect& rect, const ui::CSize& size, int width, DWORD color) override;
    void DrawEllipse(const ui::UiRect& rect, int width, DWORD color) override;
    void FillEllipse(const ui::UiRect& rect, DWORD color) override;
    void DrawPath(const ui::IPath* path, const ui::IPen* pen) override;
    void FillPath(const ui::IPath* path, const ui::IBrush* brush) override;
    void DrawImage(const ui::UiRect& paint, HBITMAP bitmap, bool hasAlpha, const ui::UiRect& dest,
                   const ui::UiRect& source, const ui::UiRect& corners, BYTE alpha, bool tileX,
                   bool tileY) override;
    void DrawText(const ui::UiRect& rect, const std::wstring& text, DWORD color, const std::wstring& font,
                  UINT flags, BYTE alpha, bool lineLimit) override;
    ui::UiRect MeasureText(const std::wstring& text, const std::wstring& font, UINT flags, int width) override;

  private:
    using Base = ui::RenderContext_GdiPlus;
    static NimRect Rect(const RECT& rect);
    static uint32_t Fade(DWORD color, BYTE alpha);
    static WSSkiaText Style(const std::wstring& text, const std::wstring& font, UINT flags);
    static bool Stroke(const ui::IPen* pen, uint32_t& color, int& width);
    bool PaintPath(const ui::IPath* path, uint32_t color, int width);
    bool Region(HDC dc);
    WSSkiaCanvas canvas_;
    bool attached_ = false;
    std::vector<NimRect> clip_;
    std::vector<uint32_t> region_;
};
