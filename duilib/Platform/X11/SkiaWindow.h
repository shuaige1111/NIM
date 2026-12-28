#pragma once
#include "WindowSurface.h"
#include "duilib/Platform/Skia/Canvas.h"
#include <xcb/xcb.h>
#include <vector>

class WSSkiaWindow final : public WSWindowSurface
{
  public:
    WSSkiaWindow(xcb_connection_t* connection, xcb_window_t window, uint8_t depth,
                 const xcb_visualtype_t& visual, int width, int height, double scale);
    ~WSSkiaWindow() override;
    NimCanvas& Canvas() override
    {
        return canvas_;
    }
    void Resize(int width, int height) override;
    void Present(NimRect region) override;

  private:
    xcb_connection_t* connection_;
    xcb_window_t window_;
    uint8_t depth_;
    float scale_;
    int width_ = 0, height_ = 0, rows_ = 0;
    xcb_pixmap_t back_ = XCB_NONE;
    xcb_gcontext_t gc_ = XCB_NONE;
    std::vector<uint32_t> pixels_, scratch_;
    WSSkiaCanvas canvas_;
};
