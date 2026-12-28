#include "SkiaWindow.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

WSSkiaWindow::WSSkiaWindow(xcb_connection_t* connection, xcb_window_t window, uint8_t depth,
                           const xcb_visualtype_t& visual, int width, int height, double scale)
    : connection_(connection), window_(window), depth_(depth), scale_(float(scale))
{
    const auto* setup = xcb_get_setup(connection_);
    bool packed = false;
    for (auto format = xcb_setup_pixmap_formats_iterator(setup); format.rem; xcb_format_next(&format))
    {
        if (format.data->depth == depth_ && format.data->bits_per_pixel == 32)
        {
            packed = true;
        }
    }
    if (!packed || setup->image_byte_order != XCB_IMAGE_ORDER_LSB_FIRST || visual.red_mask != 0xff0000 ||
        visual.green_mask != 0xff00 || visual.blue_mask != 0xff)
    {
        throw std::runtime_error("Skia requires an X11 BGRA visual.");
    }

    Resize(width, height);
    gc_ = xcb_generate_id(connection_);
    const uint32_t exposure = 0;
    auto request = xcb_create_gc_checked(connection_, gc_, window_, XCB_GC_GRAPHICS_EXPOSURES, &exposure);
    if (auto* error = xcb_request_check(connection_, request))
    {
        std::free(error);
        xcb_free_pixmap(connection_, back_);
        throw std::runtime_error("Skia X11 graphics context creation failed");
    }
}

WSSkiaWindow::~WSSkiaWindow()
{
    if (gc_)
    {
        xcb_free_gc(connection_, gc_);
    }
    if (back_)
    {
        xcb_free_pixmap(connection_, back_);
    }
}

// 新画布和服务器端缓冲都准备好后，再释放旧窗口尺寸对应的资源。
void WSSkiaWindow::Resize(int width, int height)
{
    if (width == width_ && height == height_)
    {
        return;
    }
    if (width <= 0 || height <= 0 || width > 32767 || height > 32767)
    {
        throw std::runtime_error("Invalid Skia drawable dimensions");
    }
    const size_t requestBytes = size_t(xcb_get_maximum_request_length(connection_)) * 4;
    const size_t stride = size_t(width) * sizeof(uint32_t);
    if (requestBytes < stride + 64)
    {
        throw std::runtime_error("X11 request cannot fit a scanline");
    }
    std::vector<uint32_t> pixels(size_t(width) * height, 0xff000000);
    const auto next = xcb_generate_id(connection_);
    auto request = xcb_create_pixmap_checked(connection_, depth_, next, window_, width, height);
    if (auto* error = xcb_request_check(connection_, request))
    {
        std::free(error);
        throw std::runtime_error("Skia X11 pixmap allocation failed");
    }
    if (!canvas_.Surface().Attach(pixels.data(), width, height, stride, false))
    {
        xcb_free_pixmap(connection_, next);
        throw std::runtime_error("Skia raster surface or font initialization failed");
    }
    canvas_.Surface().Begin(scale_, 0, 0, nullptr, 0);
    pixels_.swap(pixels);
    if (back_)
    {
        xcb_free_pixmap(connection_, back_);
    }
    back_ = next;
    width_ = width;
    height_ = height;
    rows_ = int(std::min(size_t(height), (requestBytes - 64) / stride));
}

// XCB 只上传损坏区域，窄矩形按行拼成紧密排列的像素块。
void WSSkiaWindow::Present(NimRect region)
{
    int left = std::clamp(int(std::floor(region.x * scale_)), 0, width_);
    int right = std::clamp(int(std::ceil(region.Right() * scale_)), 0, width_);
    int top = std::clamp(int(std::floor(region.y * scale_)), 0, height_);
    int bottom = std::clamp(int(std::ceil(region.Bottom() * scale_)), 0, height_);
    int width = right - left;
    if (width <= 0 || bottom <= top)
    {
        return;
    }
    for (int y = top; y < bottom; y += rows_)
    {
        int n = std::min(rows_, bottom - y);
        const auto* src = pixels_.data() + size_t(y) * width_ + left;
        if (width < width_)
        {
            scratch_.resize(size_t(width) * n);
            for (int row = 0; row < n; ++row)
            {
                std::copy_n(src + size_t(row) * width_, width, scratch_.data() + size_t(row) * width);
            }
            src = scratch_.data();
        }
        xcb_put_image(connection_, XCB_IMAGE_FORMAT_Z_PIXMAP, back_, gc_, width, n, left, y, 0, depth_,
                      uint32_t(size_t(width) * n * 4), reinterpret_cast<const uint8_t*>(src));
    }
    xcb_copy_area(connection_, back_, window_, gc_, left, top, left, top, width, bottom - top);
}
