#pragma once
#include "Surface.h"

// 平台负责提供像素和提交画面，控件只使用 NimCanvas 的逻辑坐标。
class WSSkiaCanvas final : public NimCanvas
{
  public:
    WSSkiaSurface& Surface()
    {
        return surface_;
    }
    void Save(NimRect clip) override;
    void Restore() override;
    void Fill(NimRect r, uint32_t color) override;
    void Line(int x1, int y1, int x2, int y2, uint32_t color, int width) override;
    void Arc(int x, int y, int radius, double start, double sweep, uint32_t color) override;
    int Width(const std::wstring& text, int size, bool bold) override;
    void Text(NimRect r, const std::wstring& text, uint32_t color, int size, int align, bool bold) override;
    int Paragraph(NimRect r, const std::wstring& text, uint32_t color, int scroll) override;
    void Pixels(NimRect r, const uint32_t* bgra, int w, int h) override;

  private:
    WSSkiaSurface surface_;
};
