#include "StdAfx.h"
#include "Win32Context.h"
#include "core/NimLog.h"
#undef min
#undef max

NimRect WSWinSkiaContext::Rect(const RECT& r)
{
    return {int(r.left), int(r.top), int(r.right - r.left), int(r.bottom - r.top)};
}

uint32_t WSWinSkiaContext::Fade(DWORD color, BYTE alpha)
{
    return (color & 0x00ffffffu) | ((((color >> 24) * alpha + 127) / 255) << 24);
}

bool WSWinSkiaContext::Resize(int width, int height, bool topDown)
{
    if (width <= 0 || height <= 0 || (width == GetWidth() && height == GetHeight()))
    {
        return false;
    }
    canvas_.Surface().Detach();
    attached_ = false;
    if (!Base::Resize(width, height, topDown))
    {
        return false;
    }
    attached_ = canvas_.Surface().Attach(GetBits(), width, height, size_t(width) * 4, !topDown);
    if (!attached_)
    {
        NimLog::Error("ui.skia.dib_attach_failed");
    }
    return true;
}

HBITMAP WSWinSkiaContext::DetachBitmap()
{
    canvas_.Surface().Detach();
    attached_ = false;
    return Base::DetachBitmap();
}

std::unique_ptr<ui::IRenderContext> WSWinSkiaContext::Clone()
{
    auto copy = std::make_unique<WSWinSkiaContext>();
    if (copy->Resize(GetWidth(), GetHeight()))
    {
        copy->BitBlt(0, 0, GetWidth(), GetHeight(), GetDC());
    }
    return copy;
}

// 圆角和嵌套剪裁在 DC 上可能对应多个矩形，保留完整区域，不能只取外框。
bool WSWinSkiaContext::Region(HDC dc)
{
    HRGN region = ::CreateRectRgn(0, 0, 0, 0);
    if (!region)
    {
        return false;
    }
    std::unique_ptr<std::remove_pointer_t<HRGN>, decltype(&::DeleteObject)> release(region, ::DeleteObject);
    if (::GetClipRgn(dc, region) != 1)
    {
        return false;
    }
    const auto bytes = ::GetRegionData(region, 0, nullptr);
    if (!bytes)
    {
        return false;
    }
    region_.resize((bytes + 3) / 4);
    auto data = reinterpret_cast<RGNDATA*>(region_.data());
    if (!::GetRegionData(region, bytes, data))
    {
        return false;
    }
    const auto* rows = reinterpret_cast<const RECT*>(data->Buffer);
    clip_.clear();
    for (DWORD i = 0; i < data->rdh.nCount; ++i)
    {
        clip_.push_back(Rect(rows[i]));
    }
    return !clip_.empty();
}

WSSkiaCanvas* WSWinSkiaContext::Begin(float scale)
{
    if (!attached_)
    {
        return nullptr;
    }
    auto dc = GetDC();
    POINT view{}, window{};
    ::GetViewportOrgEx(dc, &view);
    ::GetWindowOrgEx(dc, &window);
    const int dx = view.x - window.x, dy = view.y - window.y;
    RECT box{};
    const int type = ::GetClipBox(dc, &box);
    if (type == ERROR)
    {
        return nullptr;
    }
    // 系统控件可能刚对同一块 DIB 做过 GDI 操作，先提交再由 CPU 访问。
    ::GdiFlush();
    if (type == COMPLEXREGION)
    {
        if (!Region(dc))
        {
            return nullptr;
        }
        canvas_.Surface().Begin(scale, dx, dy, clip_.data(), int(clip_.size()));
    }
    else
    {
        ::OffsetRect(&box, dx, dy);
        const auto r = Rect(box);
        canvas_.Surface().Begin(scale, dx, dy, &r, 1);
    }
    return &canvas_;
}

void WSWinSkiaContext::DrawColor(const ui::UiRect& rect, DWORD color, BYTE alpha)
{
    if (Begin())
    {
        canvas_.Fill(Rect(rect), Fade(color, alpha));
    }
    else
    {
        Base::DrawColor(rect, color, alpha);
    }
}

void WSWinSkiaContext::DrawLine(const ui::UiRect& r, int width, DWORD color)
{
    if (Begin())
    {
        canvas_.Line(r.left, r.top, r.right, r.bottom, color, width);
    }
    else
    {
        Base::DrawLine(r, width, color);
    }
}

// 保留原生画笔的虚线和特殊端帽语义。
bool WSWinSkiaContext::Stroke(const ui::IPen* pen, uint32_t& color, int& width)
{
    auto native = dynamic_cast<ui::Pen_GdiPlus*>(const_cast<ui::IPen*>(pen));
    if (!native)
    {
        return false;
    }
    auto* line = native->GetPen();
    if (line->GetDashStyle() != Gdiplus::DashStyleSolid || line->GetStartCap() != Gdiplus::LineCapFlat ||
        line->GetEndCap() != Gdiplus::LineCapFlat || line->GetLineJoin() != Gdiplus::LineJoinMiter)
    {
        return false;
    }
    Gdiplus::Color c;
    if (line->GetColor(&c) != Gdiplus::Ok)
    {
        return false;
    }
    color = c.GetValue();
    width = std::max(1, int(line->GetWidth()));
    return true;
}

void WSWinSkiaContext::DrawLine(const ui::IPen* pen, int x1, int y1, int x2, int y2)
{
    uint32_t color;
    int width;
    if (Stroke(pen, color, width) && Begin())
    {
        canvas_.Line(x1, y1, x2, y2, color, width);
    }
    else
    {
        Base::DrawLine(pen, x1, y1, x2, y2);
    }
}

void WSWinSkiaContext::DrawBezier(const ui::IPen* pen, int x1, int y1, int x2, int y2, int x3, int y3, int x4,
                                  int y4)
{
    uint32_t color;
    int width;
    if (!Stroke(pen, color, width) || !Begin())
    {
        return Base::DrawBezier(pen, x1, y1, x2, y2, x3, y3, x4, y4);
    }
    const WSSkiaPoint points[] = {{float(x1), float(y1), 0},
                                  {float(x2), float(y2), 3},
                                  {float(x3), float(y3), 3},
                                  {float(x4), float(y4), 3}};
    canvas_.Surface().Path(points, 4, false, color, width);
}

void WSWinSkiaContext::DrawRect(const ui::UiRect& rect, int width, DWORD color)
{
    if (Begin())
    {
        canvas_.Surface().Outline(Rect(rect), color, width, 0, 0);
    }
    else
    {
        Base::DrawRect(rect, width, color);
    }
}

void WSWinSkiaContext::DrawRoundRect(const ui::UiRect& rect, const ui::CSize& size, int width, DWORD color)
{
    if (Begin())
    {
        canvas_.Surface().Outline(Rect(rect), color, width, size.cx * .5f, size.cy * .5f);
    }
    else
    {
        Base::DrawRoundRect(rect, size, width, color);
    }
}

void WSWinSkiaContext::DrawEllipse(const ui::UiRect& rect, int width, DWORD color)
{
    if (Begin())
    {
        canvas_.Surface().Oval(Rect(rect), color, std::max(1, width));
    }
    else
    {
        Base::DrawEllipse(rect, width, color);
    }
}

void WSWinSkiaContext::FillEllipse(const ui::UiRect& rect, DWORD color)
{
    if (Begin())
    {
        canvas_.Surface().Oval(Rect(rect), color, 0);
    }
    else
    {
        Base::FillEllipse(rect, color);
    }
}

bool WSWinSkiaContext::PaintPath(const ui::IPath* path, uint32_t color, int width)
{
    auto native = dynamic_cast<ui::Path_Gdiplus*>(const_cast<ui::IPath*>(path));
    if (!native || !Begin())
    {
        return false;
    }
    auto* shape = native->GetPath();
    const int count = shape->GetPointCount();
    if (count <= 0)
    {
        return true;
    }
    std::vector<Gdiplus::PointF> positions(count);
    std::vector<BYTE> types(count);
    if (shape->GetPathPoints(positions.data(), count) != Gdiplus::Ok ||
        shape->GetPathTypes(types.data(), count) != Gdiplus::Ok)
    {
        return false;
    }
    std::vector<WSSkiaPoint> points;
    points.reserve(count);
    for (int i = 0; i < count; ++i)
    {
        points.push_back({positions[i].X, positions[i].Y, types[i]});
    }
    return canvas_.Surface().Path(points.data(), count, shape->GetFillMode() == Gdiplus::FillModeWinding, color,
                                  width);
}

void WSWinSkiaContext::DrawPath(const ui::IPath* path, const ui::IPen* pen)
{
    uint32_t color;
    int width;
    if (!Stroke(pen, color, width) || !PaintPath(path, color, width))
    {
        Base::DrawPath(path, pen);
    }
}

void WSWinSkiaContext::FillPath(const ui::IPath* path, const ui::IBrush* brush)
{
    auto native = dynamic_cast<ui::Brush_Gdiplus*>(const_cast<ui::IBrush*>(brush));
    if (native && native->GetBrush() && native->GetBrush()->GetType() == Gdiplus::BrushTypeSolidColor)
    {
        Gdiplus::Color color;
        auto solid = static_cast<Gdiplus::SolidBrush*>(native->GetBrush());
        if (solid->GetColor(&color) == Gdiplus::Ok && PaintPath(path, color.GetValue(), 0))
        {
            return;
        }
    }
    Base::FillPath(path, brush);
}

void WSWinSkiaContext::DrawImage(const ui::UiRect& paint, HBITMAP bitmap, bool hasAlpha, const ui::UiRect& dest,
                                 const ui::UiRect& source, const ui::UiRect& corners, BYTE alpha, bool tileX,
                                 bool tileY)
{
    RECT visible{};
    if (!bitmap || !alpha || !::IntersectRect(&visible, &paint, &dest))
    {
        return;
    }
    DIBSECTION dib{};
    if (tileX || tileY || ::GetObjectW(bitmap, sizeof(dib), &dib) != sizeof(dib) || !dib.dsBm.bmBits ||
        dib.dsBm.bmBitsPixel != 32 || dib.dsBmih.biHeight >= 0 || !Begin())
    {
        return Base::DrawImage(paint, bitmap, hasAlpha, dest, source, corners, alpha, tileX, tileY);
    }
    auto scaled = corners;
    ui::DpiManager::GetInstance()->ScaleRect(scaled);
    const int sx[] = {source.left, source.left + corners.left, source.right - corners.right, source.right};
    const int sy[] = {source.top, source.top + corners.top, source.bottom - corners.bottom, source.bottom};
    const int dx[] = {dest.left, dest.left + scaled.left, dest.right - scaled.right, dest.right};
    const int dy[] = {dest.top, dest.top + scaled.top, dest.bottom - scaled.bottom, dest.bottom};
    canvas_.Save(Rect(visible));
    for (int y = 0; y < 3; ++y)
    {
        for (int x = 0; x < 3; ++x)
        {
            NimRect from{sx[x], sy[y], sx[x + 1] - sx[x], sy[y + 1] - sy[y]};
            NimRect to{dx[x], dy[y], dx[x + 1] - dx[x], dy[y + 1] - dy[y]};
            canvas_.Surface().Pixels(to, static_cast<const uint32_t*>(dib.dsBm.bmBits), dib.dsBm.bmWidth,
                                     dib.dsBm.bmHeight, dib.dsBm.bmWidthBytes, from, !hasAlpha, alpha);
        }
    }
    canvas_.Restore();
}

WSSkiaText WSWinSkiaContext::Style(const std::wstring& text, const std::wstring& font, UINT flags)
{
    const auto* info = ui::GlobalManager::GetTFontInfo(font);
    WSSkiaText style{text.data(), text.size()};
    style.family = info->sFontName.c_str();
    // AddFont 保存的是已经按 DPI 换算过的像素字号，只有缺省字号需要换算。
    if (info->iSize > 0)
    {
        style.size = info->iSize;
    }
    else
    {
        ui::DpiManager::GetInstance()->ScaleInt(style.size);
    }
    style.bold = info->bBold;
    style.italic = info->bItalic;
    style.underline = info->bUnderline;
    style.align = (flags & DT_CENTER) ? 1 : (flags & DT_RIGHT) ? 2 : 0;
    style.vertical = (flags & DT_VCENTER) ? 1 : (flags & DT_BOTTOM) ? 2 : 0;
    style.wrap = (flags & DT_SINGLELINE) == 0;
    style.ellipsis = (flags & DT_END_ELLIPSIS) != 0;
    style.clip = (flags & DT_NOCLIP) == 0;
    return style;
}

void WSWinSkiaContext::DrawText(const ui::UiRect& rect, const std::wstring& text, DWORD color,
                                const std::wstring& font, UINT flags, BYTE alpha, bool lineLimit)
{
    if (!Begin() || (lineLimit && !(flags & DT_SINGLELINE)))
    {
        return Base::DrawText(rect, text, color, font, flags, alpha, lineLimit);
    }
    auto style = Style(text, font, flags);
    style.color = Fade(color, alpha);
    canvas_.Surface().PaintText(Rect(rect), style, 0);
}

ui::UiRect WSWinSkiaContext::MeasureText(const std::wstring& text, const std::wstring& font, UINT flags,
                                         int width)
{
    auto style = Style(text, font, flags);
    const auto size = canvas_.Surface().Measure(style, width > 0 ? width : 0);
    return ui::UiRect(0, 0, size.w, size.h);
}
