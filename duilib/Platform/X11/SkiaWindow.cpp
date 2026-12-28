#include "SkiaWindow.h"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>

WSSkiaWindow::WSSkiaWindow(xcb_connection_t* connection, xcb_window_t window, uint8_t depth,
                           const xcb_visualtype_t& visual, int width, int height, double scale)
    : connection_(connection), window_(window), depth_(depth), scale_(float(scale))
{
    const auto* setup = xcb_get_setup(connection_);
    bool packed = false;
    for (auto format = xcb_setup_pixmap_formats_iterator(setup); format.rem; xcb_format_next(&format))
        if (format.data->depth == depth_ && format.data->bits_per_pixel == 32)
            packed = true;
    if (!packed || setup->image_byte_order != XCB_IMAGE_ORDER_LSB_FIRST || visual.red_mask != 0xff0000 ||
        visual.green_mask != 0xff00 || visual.blue_mask != 0xff)
        throw std::runtime_error("Skia requires an X11 BGRA visual.");

    Resize(width, height);
    gc_ = xcb_generate_id(connection_);
    const uint32_t exposure = 0;
    auto request = xcb_create_gc_checked(connection_, gc_, window_, XCB_GC_GRAPHICS_EXPOSURES, &exposure);
    if (auto* error = xcb_request_check(connection_, request)) {
        std::free(error);
        xcb_free_pixmap(connection_, back_);
        throw std::runtime_error("Skia X11 graphics context creation failed");
    }
}

WSSkiaWindow::~WSSkiaWindow()
{
    if (gc_)
        xcb_free_gc(connection_, gc_);
    if (back_)
        xcb_free_pixmap(connection_, back_);
}

// 新画布和服务器端缓冲都准备好后，再释放旧窗口尺寸对应的资源。
void WSSkiaWindow::Resize(int width, int height)
{
    if (width == width_ && height == height_)
        return;
    if (width <= 0 || height <= 0 || width > 32767 || height > 32767)
        throw std::runtime_error("Invalid Skia drawable dimensions");
    const size_t requestBytes = size_t(xcb_get_maximum_request_length(connection_)) * 4;
    const size_t stride = size_t(width) * sizeof(uint32_t);
    if (requestBytes < stride + 64)
        throw std::runtime_error("X11 request cannot fit a scanline");
    std::vector<uint32_t> pixels(size_t(width) * height, 0xff000000);
    const auto next = xcb_generate_id(connection_);
    auto request = xcb_create_pixmap_checked(connection_, depth_, next, window_, width, height);
    if (auto* error = xcb_request_check(connection_, request)) {
        std::free(error);
        throw std::runtime_error("Skia X11 pixmap allocation failed");
    }
    if (!canvas_.Surface().Attach(pixels.data(), width, height, stride, false)) {
        xcb_free_pixmap(connection_, next);
        throw std::runtime_error("Skia raster surface or font initialization failed");
    }
    canvas_.Surface().Begin(scale_, 0, 0, nullptr, 0);
    pixels_.swap(pixels);
    if (back_)
        xcb_free_pixmap(connection_, back_);
    back_ = next;
    width_ = width;
    height_ = height;
    rows_ = int(std::min(size_t(height), (requestBytes - 64) / stride));
}

// 大窗口按 XCB 的单次请求上限分段上传，最后一次复制整帧，避免半屏刷新。
void WSSkiaWindow::Present()
{
    for (int y = 0; y < height_; y += rows_) {
        const int h = std::min(rows_, height_ - y);
        const auto* data = reinterpret_cast<const uint8_t*>(pixels_.data() + size_t(y) * width_);
        xcb_put_image(connection_, XCB_IMAGE_FORMAT_Z_PIXMAP, back_, gc_, width_, h, 0, y, 0, depth_,
                      uint32_t(size_t(width_) * h * 4), data);
    }
    xcb_copy_area(connection_, back_, window_, gc_, 0, 0, 0, 0, width_, height_);
}
