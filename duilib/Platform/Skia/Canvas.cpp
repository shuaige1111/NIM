#include "Canvas.h"

void WSSkiaCanvas::Save(NimRect clip)
{
    surface_.Save(clip);
}

void WSSkiaCanvas::Restore()
{
    surface_.Restore();
}

void WSSkiaCanvas::Fill(NimRect r, uint32_t color)
{
    surface_.Fill(r, color);
}

void WSSkiaCanvas::Line(int x1, int y1, int x2, int y2, uint32_t color, int width)
{
    surface_.Line(x1, y1, x2, y2, color, width);
}

void WSSkiaCanvas::Arc(int x, int y, int radius, double start, double sweep, uint32_t color)
{
    surface_.Arc(x, y, radius, start, sweep, color);
}

int WSSkiaCanvas::Width(const std::wstring& text, int size, bool bold)
{
    WSSkiaText style{text.data(), text.size()};
    style.size = size;
    style.bold = bold;
    return surface_.Measure(style, 0).w;
}

void WSSkiaCanvas::Text(NimRect rect, const std::wstring& text, uint32_t color, int size, int align, bool bold)
{
    WSSkiaText style{text.data(), text.size()};
    style.size = size;
    style.bold = bold;
    style.color = color;
    style.align = align;
    surface_.PaintText(rect, style, 0);
}

int WSSkiaCanvas::Paragraph(NimRect rect, const std::wstring& text, uint32_t color, int scroll)
{
    WSSkiaText style{text.data(), text.size()};
    style.wrap = true;
    style.vertical = 0;
    style.color = color;
    return surface_.PaintText(rect, style, scroll);
}

void WSSkiaCanvas::Pixels(NimRect r, const uint32_t* bgra, int width, int height)
{
    surface_.Pixels(r, bgra, width, height, size_t(width) * 4, {0, 0, width, height});
}
