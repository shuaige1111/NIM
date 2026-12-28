#include "Canvas.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

CairoCanvas::CairoCanvas(xcb_connection_t* c, xcb_window_t id, xcb_visualtype_t* visual, int w, int h,
                         double scale)
    : screen_(cairo_xcb_surface_create(c, id, visual, w, h)), scale_(scale)
{
    font_ = pango_font_description_new();
    pango_font_description_set_family(font_, "Noto Sans CJK SC, sans-serif");
    Resize(w, h);
}

bool CairoCanvas::Ready() const
{
    return layout_ && cairo_surface_status(screen_) == CAIRO_STATUS_SUCCESS &&
           cairo_surface_status(buffer_) == CAIRO_STATUS_SUCCESS && cairo_status(cr_) == CAIRO_STATUS_SUCCESS;
}

void CairoCanvas::Reset()
{
    if (layout_)
    {
        g_object_unref(layout_);
    }
    if (cr_)
    {
        cairo_destroy(cr_);
    }
    if (buffer_)
    {
        cairo_surface_destroy(buffer_);
    }
}

CairoCanvas::~CairoCanvas()
{
    Reset();
    pango_font_description_free(font_);
    cairo_surface_destroy(screen_);
}

// 在后缓冲整帧绘制，最后一次性提交，避免弹窗和表格刷新时露出空白。
void CairoCanvas::Resize(int w, int h)
{
    Reset();
    cairo_xcb_surface_set_size(screen_, w, h);
    buffer_ = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
    cr_ = cairo_create(buffer_);
    cairo_scale(cr_, scale_, scale_);
    layout_ = pango_cairo_create_layout(cr_);
}

void CairoCanvas::Pixels(NimRect r, const uint32_t* bgra, int width, int height)
{
    if (r.w <= 0 || r.h <= 0 || !bgra || width <= 0 || height <= 0)
    {
        return;
    }
    auto* data = reinterpret_cast<unsigned char*>(const_cast<uint32_t*>(bgra));
    auto* surface = cairo_image_surface_create_for_data(data, CAIRO_FORMAT_ARGB32, width, height, width * 4);
    Save(r);
    cairo_translate(cr_, r.x, r.y);
    cairo_scale(cr_, double(r.w) / width, double(r.h) / height);
    cairo_set_source_surface(cr_, surface, 0, 0);
    cairo_paint(cr_);
    Restore();
    cairo_surface_destroy(surface);
}

void CairoCanvas::Present(NimRect region)
{
    auto* dc = cairo_create(screen_);
    cairo_rectangle(dc, std::floor(region.x * scale_), std::floor(region.y * scale_),
                    std::ceil(region.w * scale_) + 1, std::ceil(region.h * scale_) + 1);
    cairo_clip(dc);
    cairo_set_source_surface(dc, buffer_, 0, 0);
    cairo_set_operator(dc, CAIRO_OPERATOR_SOURCE);
    cairo_paint(dc);
    cairo_destroy(dc);
    cairo_surface_flush(screen_);
    if (cairo_surface_status(screen_) != CAIRO_STATUS_SUCCESS || cairo_status(cr_) != CAIRO_STATUS_SUCCESS)
    {
        throw std::runtime_error("Cairo rendering failed");
    }
}

void CairoCanvas::Color(uint32_t c)
{
    cairo_set_source_rgba(cr_, ((c >> 16) & 255) / 255., ((c >> 8) & 255) / 255., (c & 255) / 255.,
                          (c >> 24) / 255.);
}

void CairoCanvas::Save(NimRect r)
{
    cairo_save(cr_);
    cairo_rectangle(cr_, r.x, r.y, std::max(0, r.w), std::max(0, r.h));
    cairo_clip(cr_);
}

void CairoCanvas::Restore()
{
    cairo_restore(cr_);
}

void CairoCanvas::Fill(NimRect r, uint32_t color)
{
    if (!color || r.w <= 0 || r.h <= 0)
    {
        return;
    }
    Color(color);
    cairo_rectangle(cr_, r.x, r.y, r.w, r.h);
    cairo_fill(cr_);
}

void CairoCanvas::Line(int x, int y, int x2, int y2, uint32_t color, int width)
{
    Color(color);
    cairo_set_line_width(cr_, width);
    cairo_move_to(cr_, x + 0.5, y + 0.5);
    cairo_line_to(cr_, x2 + 0.5, y2 + 0.5);
    cairo_stroke(cr_);
}

void CairoCanvas::Arc(int x, int y, int radius, double start, double sweep, uint32_t color)
{
    Color(color);
    cairo_move_to(cr_, x, y);
    cairo_arc(cr_, x, y, radius, start, start + sweep);
    cairo_close_path(cr_);
    cairo_fill(cr_);
}

void CairoCanvas::Set(const std::wstring& value, int size, bool bold, int width, bool wrap)
{
    auto utf = NimResources::Utf8(value);
    pango_font_description_set_absolute_size(font_, size * PANGO_SCALE);
    pango_font_description_set_weight(font_, bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    pango_layout_set_font_description(layout_, font_);
    pango_layout_set_single_paragraph_mode(layout_, !wrap);
    pango_layout_set_wrap(layout_, PANGO_WRAP_WORD_CHAR);
    pango_layout_set_width(layout_, width < 0 ? -1 : width * PANGO_SCALE);
    pango_layout_set_ellipsize(layout_, !wrap && width > 0 ? PANGO_ELLIPSIZE_END : PANGO_ELLIPSIZE_NONE);
    pango_layout_set_text(layout_, utf.data(), static_cast<int>(utf.size()));
}

int CairoCanvas::Width(const std::wstring& value, int size, bool bold)
{
    Set(value, size, bold);
    int w = 0;
    pango_layout_get_pixel_size(layout_, &w, nullptr);
    return w;
}

// 测量与绘制共用 Pango 布局，用实际字形外框避免中文字下沿碰到行线。
void CairoCanvas::Text(NimRect r, const std::wstring& value, uint32_t color, int size, int align, bool bold)
{
    if (value.empty() || r.w <= 0 || r.h <= 0)
    {
        return;
    }
    Set(value, size, bold, r.w);
    PangoRectangle ink{}, logical{};
    pango_layout_get_pixel_extents(layout_, &ink, &logical);
    int left = r.x + (align == 1 ? (r.w - logical.width) / 2 : align == 2 ? r.w - logical.width : 0);
    int top = r.y + (r.h - logical.height) / 2 - logical.y;
    if (ink.height <= r.h)
    {
        top = std::clamp(top, r.y - ink.y, r.Bottom() - ink.height - ink.y);
    }
    Save(r);
    Color(color);
    cairo_move_to(cr_, left, top);
    pango_cairo_show_layout(cr_, layout_);
    Restore();
}

int CairoCanvas::Paragraph(NimRect r, const std::wstring& value, uint32_t color, int scroll)
{
    Set(value, 14, false, r.w, true);
    int h = 0;
    pango_layout_get_pixel_size(layout_, nullptr, &h);
    Save(r);
    Color(color);
    cairo_move_to(cr_, r.x, r.y - scroll);
    pango_cairo_show_layout(cr_, layout_);
    Restore();
    return std::max(0, h - r.h);
}
