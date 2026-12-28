#pragma once
#include "duilib/Platform/X11/WindowSurface.h"
#include "duilib/Portable/Resources.h"
#include <cairo/cairo-xcb.h>
#include <pango/pangocairo.h>

class CairoCanvas final : public NimCanvas, public WSWindowSurface
{
  public:
    CairoCanvas(xcb_connection_t* c, xcb_window_t id, xcb_visualtype_t* visual, int w, int h, double scale);
    ~CairoCanvas() override;
    NimCanvas& Canvas() override
    {
        return *this;
    }
    bool Ready() const;
    void Resize(int w, int h) override;
    void Present(NimRect region) override;
    void Pixels(NimRect r, const uint32_t* bgra, int width, int height) override;
    void Save(NimRect clip) override;
    void Restore() override;
    void Fill(NimRect r, uint32_t color) override;
    void Line(int x1, int y1, int x2, int y2, uint32_t color, int width) override;
    void Arc(int x, int y, int radius, double start, double sweep, uint32_t color) override;
    int Width(const std::wstring& text, int size, bool bold) override;
    void Text(NimRect r, const std::wstring& text, uint32_t color, int size, int align, bool bold) override;
    int Paragraph(NimRect r, const std::wstring& text, uint32_t color, int scroll) override;

  private:
    cairo_surface_t *screen_, *buffer_ = nullptr;
    cairo_t* cr_ = nullptr;
    PangoLayout* layout_ = nullptr;
    PangoFontDescription* font_ = nullptr;
    double scale_;
    void Color(uint32_t value);
    void Set(const std::wstring& value, int size, bool bold, int width = -1, bool wrap = false);
    void Reset();
};
