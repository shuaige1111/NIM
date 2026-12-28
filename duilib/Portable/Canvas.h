#pragma once
#include <cstdint>
#include <string>

struct NimRect
{
    int x{}, y{}, w{}, h{};
    int Right() const
    {
        return x + w;
    }
    int Bottom() const
    {
        return y + h;
    }
    bool Has(int px, int py) const
    {
        return px >= x && px < Right() && py >= y && py < Bottom();
    }
    NimRect Inset(int dx, int dy) const
    {
        return {x + dx, y + dy, w - 2 * dx, h - 2 * dy};
    }
};

class NimCanvas
{
  public:
    virtual ~NimCanvas() = default;
    virtual void Save(NimRect clip) = 0;
    virtual void Restore() = 0;
    virtual void Fill(NimRect r, uint32_t color) = 0;
    virtual void Line(int x1, int y1, int x2, int y2, uint32_t color, int width = 1) = 0;
    virtual void Arc(int x, int y, int radius, double start, double sweep, uint32_t color) = 0;
    virtual int Width(const std::wstring& text, int size = 14, bool bold = false) = 0;
    virtual void Text(NimRect r, const std::wstring& text, uint32_t color, int size = 14, int align = 0,
                      bool bold = false) = 0;
    virtual int Paragraph(NimRect r, const std::wstring& text, uint32_t color, int scroll) = 0;
    virtual void Pixels(NimRect r, const uint32_t* bgra, int width, int height) = 0;
    void Stroke(NimRect r, uint32_t color)
    {
        if (r.w <= 0 || r.h <= 0)
        {
            return;
        }
        Fill({r.x, r.y, r.w, 1}, color);
        Fill({r.x, r.Bottom() - 1, r.w, 1}, color);
        Fill({r.x, r.y, 1, r.h}, color);
        Fill({r.Right() - 1, r.y, 1, r.h}, color);
    }
};
