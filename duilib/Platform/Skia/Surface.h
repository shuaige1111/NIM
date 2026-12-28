#pragma once
#include "duilib/Portable/Canvas.h"
#include <cstddef>

#if defined(_WIN32) && defined(NIM_SKIA_EXPORTS)
#define WS_SKIA_API __declspec(dllexport)
#elif defined(_WIN32)
#define WS_SKIA_API __declspec(dllimport)
#else
#define WS_SKIA_API __attribute__((visibility("default")))
#endif

// 固定布局的参数由 NimDui 持有，所有 Skia 对象和字符串都在 NimSkia 内部创建、释放。
struct WSSkiaText
{
    const wchar_t* value = nullptr;
    size_t length = 0;
    const wchar_t* family = nullptr;
    uint32_t color = 0xff000000;
    int size = 14, align = 0, vertical = 1;
    bool bold = false, italic = false, underline = false;
    bool wrap = false, ellipsis = true, clip = true;
};

struct WSSkiaPoint
{
    float x, y;
    uint8_t type;
};

class WS_SKIA_API WSSkiaSurface final
{
  public:
    WSSkiaSurface();
    ~WSSkiaSurface();
    WSSkiaSurface(const WSSkiaSurface&) = delete;
    WSSkiaSurface& operator=(const WSSkiaSurface&) = delete;

    static bool TextReady();
    bool Attach(void* pixels, int width, int height, size_t stride, bool bottomUp);
    void Detach();
    // 导出使用独立画布，编码结果由当前画布持有，跨模块调用方只复制字节。
    bool BeginPdf(int width, int height);
    const uint8_t* FinishExport(size_t& length);
    void Begin(float scale, int offsetX, int offsetY, const NimRect* clip, int count);
    void Save(NimRect clip);
    void Restore();
    void Fill(NimRect rect, uint32_t color);
    void Line(int x1, int y1, int x2, int y2, uint32_t color, int width);
    void Arc(int x, int y, int radius, double start, double sweep, uint32_t color);
    void Outline(NimRect rect, uint32_t color, int width, float radiusX, float radiusY);
    void Oval(NimRect rect, uint32_t color, int width);
    bool Path(const WSSkiaPoint* points, int count, bool winding, uint32_t color, int width);
    void Pixels(NimRect dest, const uint32_t* pixels, int width, int height, size_t stride, NimRect source,
                bool opaque = false, uint8_t alpha = 255);
    NimRect Measure(const WSSkiaText& text, int width);
    int PaintText(NimRect rect, const WSSkiaText& text, int scroll);

  private:
    class Impl;
    Impl* impl_;
};
