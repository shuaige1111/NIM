#pragma once
#include "WSWidget.h"
#include <array>

struct WS_UI_API WSTransform
{
    double a = 1, b = 0, c = 0, d = 1, tx = 0, ty = 0;
    static WSTransform Rotation(double angle, double x, double y);
    WSTransform Then(const WSTransform& next) const;
};

class WS_UI_API WSPath final
{
  public:
    struct Vertex
    {
        double x, y;
        bool start;
    };
    WSPath& Move(double x, double y);
    WSPath& Line(double x, double y);
    WSPath& Cubic(double ax, double ay, double bx, double by, double x, double y);
    WSPath& Close();
    void Draw(NimCanvas& p, uint32_t color, int width = 1, WSTransform transform = {}) const;
    void Fill(NimCanvas& p, uint32_t color, WSTransform transform = {}) const;

  private:
    std::vector<Vertex> points_;
    size_t first_ = 0;
    std::vector<Vertex> Map(WSTransform transform) const;
};

class WS_UI_API WSPainter final
{
  public:
    static void RoundRect(NimCanvas& p, NimRect r, int radius, uint32_t color);
    static void Gradient(NimCanvas& p, NimRect r, uint32_t first, uint32_t last, bool vertical = false);
    static void Radial(NimCanvas& p, NimRect r, uint32_t inner, uint32_t outer);
    static void Shadow(NimCanvas& p, NimRect r, int radius, int blur, uint32_t color);
    static void Blur(std::vector<uint32_t>& pixels, int width, int height, int radius);
    static uint32_t Blend(uint32_t from, uint32_t to, double t);
    static const std::vector<std::wstring>& Icons();
    static bool Icon(NimCanvas& p, NimRect r, const std::wstring& name, uint32_t color, int weight = 0,
                     bool fill = false);
};

class WS_UI_API WSIcon final : public WSWidget
{
  public:
    WSIcon() : WSWidget(L"WSIcon")
    {
    }

  private:
    void Draw(NimCanvas& p) override;
};
