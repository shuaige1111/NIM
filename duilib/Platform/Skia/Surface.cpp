#include "Surface.h"
#include <list>
#include <map>
#include <tuple>
#include "include/core/SkCanvas.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkImage.h"
#include "include/core/SkMilestone.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRegion.h"
#include "include/core/SkPath.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkDocument.h"
#include "include/core/SkData.h"
#include "include/docs/SkPDFDocument.h"
#include "include/encode/SkPngEncoder.h"
#include "modules/skparagraph/include/ParagraphBuilder.h"
#include "modules/skunicode/include/SkUnicode_icu.h"
#ifdef _WIN32
#include "include/ports/SkTypeface_win.h"
#else
#include "include/ports/SkFontMgr_fontconfig.h"
#endif
#include <algorithm>
#include <cmath>
#include <string>

static_assert(SK_MILESTONE == 126, "Unsupported Skia SDK");

class WSSkiaSurface::Impl final
{
  public:
    using Paragraph = skia::textlayout::Paragraph;
    using Collection = skia::textlayout::FontCollection;

    // 每个绘制线程保留自己的字体和文字排版资源，回切时只重建窗口的像素画布。
    struct WSTextEngine
    {
        sk_sp<Collection> fonts;
        sk_sp<SkUnicode> unicode;
        std::vector<SkString> families;

        WSTextEngine()
        {
#ifdef _WIN32
            auto manager = SkFontMgr_New_DirectWrite();
            if (!manager)
            {
                manager = SkFontMgr_New_GDI();
            }
            families = {SkString("Microsoft YaHei UI"), SkString("Segoe UI"), SkString("Segoe UI Symbol")};
#else
            auto manager = SkFontMgr_New_FontConfig(nullptr);
            families = {SkString("Noto Sans CJK SC"), SkString("DejaVu Sans"), SkString("sans-serif")};
#endif
            if (manager)
            {
                fonts = sk_make_sp<Collection>();
                fonts->setDefaultFontManager(std::move(manager), families);
            }
            unicode = SkUnicodes::ICU::Make();
        }
    };

    static const WSTextEngine& TextEngine()
    {
        static thread_local const WSTextEngine engine;
        return engine;
    }

    // Windows 的 wchar_t 是 UTF-16，Linux 需要把非 BMP 字符转成代理对。
    static std::u16string Utf16(const wchar_t* value, size_t length, bool single)
    {
        std::u16string result;
        result.reserve(length);
        for (size_t i = 0; i < length; ++i)
        {
            uint32_t c = value[i];
            if (single && (c == '\n' || c == '\r'))
            {
                c = ' ';
            }
            if (sizeof(wchar_t) == 2 || c <= 0xffff)
            {
                result.push_back(char16_t(c));
            }
            else if (c <= 0x10ffff)
            {
                c -= 0x10000;
                result.push_back(char16_t(0xd800 + (c >> 10)));
                result.push_back(char16_t(0xdc00 + (c & 1023)));
            }
            else
            {
                result.push_back(0xfffd);
            }
        }
        return result;
    }

    // 两端使用相同的字体回退、断行和省略规则，测量不依赖窗口是否已创建。
    using LayoutKey =
        std::tuple<std::wstring, std::wstring, uint32_t, int, int, int, bool, bool, bool, bool, bool>;
    using Recency = std::list<LayoutKey>;
    struct LayoutEntry
    {
        std::shared_ptr<Paragraph> paragraph;
        Recency::iterator position;
    };
    Recency recent_;
    std::map<LayoutKey, LayoutEntry> layouts_;

    // 按逻辑像素排版，设备缩放由 Begin 处理。长段落不驻留，避免日志挤掉常用标签。
    std::shared_ptr<Paragraph> Layout(const WSSkiaText& text, int width)
    {
        const auto& engine = TextEngine();
        if (!text.value || !text.length || !engine.fonts || !engine.unicode)
        {
            return {};
        }
        const bool cacheable = text.length <= 128;
        LayoutKey key;
        if (cacheable)
        {
            key = std::make_tuple(std::wstring(text.value, text.length), text.family ? text.family : L"",
                                  text.color, text.size, width, text.align, text.bold, text.italic,
                                  text.underline, text.wrap, text.ellipsis);
            auto it = layouts_.find(key);
            if (it != layouts_.end())
            {
                recent_.splice(recent_.begin(), recent_, it->second.position);
                return it->second.paragraph;
            }
        }
        skia::textlayout::TextStyle style;
        style.setColor(text.color);
        style.setFontSize(float(std::max(1, text.size)));
        style.setFontStyle(SkFontStyle(text.bold ? SkFontStyle::kBold_Weight : SkFontStyle::kNormal_Weight,
                                       SkFontStyle::kNormal_Width,
                                       text.italic ? SkFontStyle::kItalic_Slant : SkFontStyle::kUpright_Slant));
        auto names = engine.families;
        if (text.family && *text.family)
        {
            const auto family = Utf16(text.family, std::char_traits<wchar_t>::length(text.family), true);
            const auto utf8 = SkUnicode::convertUtf16ToUtf8(family);
            names.insert(names.begin(), SkString(utf8.c_str()));
        }
        style.setFontFamilies(std::move(names));
        style.setLocale(SkString("zh-Hans"));
        if (text.underline)
        {
            style.setDecoration(skia::textlayout::TextDecoration::kUnderline);
        }
        skia::textlayout::ParagraphStyle paragraph;
        paragraph.setTextStyle(style);
        paragraph.setReplaceTabCharacters(true);
        if (!text.wrap)
        {
            paragraph.setMaxLines(1);
            if (width > 0 && text.ellipsis)
            {
                paragraph.setEllipsis(SkString("…"));
            }
        }
        using Align = skia::textlayout::TextAlign;
        if (width > 0 && (text.wrap || text.ellipsis))
        {
            paragraph.setTextAlign(text.align == 1   ? Align::kCenter
                                   : text.align == 2 ? Align::kRight
                                                     : Align::kLeft);
        }
        auto builder = skia::textlayout::ParagraphBuilder::make(paragraph, engine.fonts, engine.unicode);
        if (!builder)
        {
            return {};
        }
        builder->addText(Utf16(text.value, text.length, !text.wrap));
        std::shared_ptr<Paragraph> result = builder->Build();
        if (result)
        {
            result->layout(width > 0 && (text.wrap || text.ellipsis) ? float(width) : 10000000.f);
        }
        if (result && cacheable)
        {
            recent_.push_front(key);
            layouts_.emplace(std::move(key), LayoutEntry{result, recent_.begin()});
            if (recent_.size() > 384)
            {
                layouts_.erase(recent_.back());
                recent_.pop_back();
            }
        }
        return result;
    }

    static SkRect Rect(NimRect r)
    {
        return SkRect::MakeXYWH(float(r.x), float(r.y), float(r.w), float(r.h));
    }

    static SkPaint Paint(uint32_t color, int width = 0)
    {
        SkPaint paint;
        paint.setColor(color);
        paint.setAntiAlias(true);
        if (width > 0)
        {
            paint.setStyle(SkPaint::kStroke_Style);
            paint.setStrokeWidth(float(width));
        }
        return paint;
    }

    std::unique_ptr<SkCanvas> raster;
    SkCanvas* canvas = nullptr;
    SkDynamicMemoryWStream bytes;
    sk_sp<SkDocument> document;
    sk_sp<SkData> encoded;
    int height = 0;
    bool flipped = false;
};

WSSkiaSurface::WSSkiaSurface() : impl_(new Impl)
{
}

WSSkiaSurface::~WSSkiaSurface()
{
    delete impl_;
}

bool WSSkiaSurface::TextReady()
{
    const auto& engine = Impl::TextEngine();
    return engine.fonts && engine.unicode;
}

// 直接写入窗口的预乘 BGRA 后缓冲，像素所有权保留在窗口端。
bool WSSkiaSurface::Attach(void* pixels, int width, int height, size_t stride, bool bottomUp)
{
    if (!pixels || width < 1 || height < 1 || stride < size_t(width) * 4 || !TextReady())
    {
        return false;
    }
    auto info = SkImageInfo::Make(width, height, kBGRA_8888_SkColorType, kPremul_SkAlphaType);
    auto canvas = SkCanvas::MakeRasterDirect(info, pixels, stride);
    if (!canvas)
    {
        return false;
    }
    impl_->height = height;
    impl_->flipped = bottomUp;
    Detach();
    impl_->raster = std::move(canvas);
    impl_->canvas = impl_->raster.get();
    return true;
}

void WSSkiaSurface::Detach()
{
    impl_->canvas = nullptr;
    impl_->raster.reset();
    if (impl_->document)
    {
        impl_->document->abort();
        impl_->document.reset();
    }
    impl_->bytes.reset();
    impl_->encoded.reset();
}

// 先按设备像素裁剪，再把控件坐标转换到屏幕。每次进入从未裁剪的状态开始。
void WSSkiaSurface::Begin(float scale, int offsetX, int offsetY, const NimRect* clip, int count)
{
    auto& canvas = *impl_->canvas;
    canvas.restoreToCount(1);
    canvas.save();
    if (clip)
    {
        SkRegion region;
        for (int i = 0; i < count; ++i)
        {
            auto r = clip[i];
            if (impl_->flipped)
            {
                r.y = impl_->height - r.Bottom();
            }
            region.op(SkIRect::MakeXYWH(r.x, r.y, r.w, r.h), SkRegion::kUnion_Op);
        }
        canvas.clipRegion(region);
    }
    if (impl_->flipped)
    {
        canvas.translate(0, float(impl_->height));
        canvas.scale(1, -1);
    }
    canvas.translate(float(offsetX), float(offsetY));
    canvas.scale(scale, scale);
}

void WSSkiaSurface::Save(NimRect clip)
{
    impl_->canvas->save();
    impl_->canvas->clipRect(Impl::Rect(clip));
}

void WSSkiaSurface::Restore()
{
    if (impl_->canvas->getSaveCount() > 2)
    {
        impl_->canvas->restore();
    }
}

void WSSkiaSurface::Fill(NimRect rect, uint32_t color)
{
    if (rect.w <= 0 || rect.h <= 0 || !(color >> 24))
    {
        return;
    }
    // 紧邻的色带和网格共享像素边界，非整数缩放时也不留半透明接缝。
    SkPaint paint;
    paint.setColor(color);
    impl_->canvas->drawRect(Impl::Rect(rect), paint);
}

void WSSkiaSurface::Line(int x1, int y1, int x2, int y2, uint32_t color, int width)
{
    const float shift = width % 2 ? .5f : 0.f;
    impl_->canvas->drawLine(x1 + shift, y1 + shift, x2 + shift, y2 + shift,
                            Impl::Paint(color, std::max(width, 1)));
}

void WSSkiaSurface::Arc(int x, int y, int radius, double start, double sweep, uint32_t color)
{
    if (radius < 1)
    {
        return;
    }
    constexpr double degree = 180. / 3.141592653589793;
    auto rect = SkRect::MakeXYWH(float(x - radius), float(y - radius), float(radius) * 2, float(radius) * 2);
    impl_->canvas->drawArc(rect, float(start * degree), float(sweep * degree), true, Impl::Paint(color));
}

void WSSkiaSurface::Outline(NimRect rect, uint32_t color, int width, float rx, float ry)
{
    impl_->canvas->drawRoundRect(Impl::Rect(rect), rx, ry, Impl::Paint(color, std::max(1, width)));
}

void WSSkiaSurface::Oval(NimRect rect, uint32_t color, int width)
{
    impl_->canvas->drawOval(Impl::Rect(rect), Impl::Paint(color, width));
}

// 路径用起点、直线、三次曲线和闭合位传递，不依赖平台的图形对象。
bool WSSkiaSurface::Path(const WSSkiaPoint* points, int count, bool winding, uint32_t color, int width)
{
    SkPath path;
    path.setFillType(winding ? SkPathFillType::kWinding : SkPathFillType::kEvenOdd);
    for (int i = 0; i < count; ++i)
    {
        const auto& p = points[i];
        switch (p.type & 7)
        {
        case 0:
            path.moveTo(p.x, p.y);
            break;
        case 1:
            path.lineTo(p.x, p.y);
            break;
        case 3:
            if (count - i < 3)
            {
                return false;
            }
            path.cubicTo(p.x, p.y, points[i + 1].x, points[i + 1].y, points[i + 2].x, points[i + 2].y);
            i += 2;
            break;
        default:
            return false;
        }
        if (points[i].type & 0x80)
        {
            path.close();
        }
    }
    impl_->canvas->drawPath(path, Impl::Paint(color, width));
    return true;
}

// 像素由调用方持有，绘制返回后不再引用这块内存。
void WSSkiaSurface::Pixels(NimRect dest, const uint32_t* pixels, int width, int height, size_t stride,
                           NimRect source, bool opaque, uint8_t alpha)
{
    if (!pixels || width < 1 || height < 1 || stride < size_t(width) * 4 || dest.w < 1 || dest.h < 1 ||
        source.w < 1 || source.h < 1 || !alpha)
    {
        return;
    }
    const auto info = SkImageInfo::Make(width, height, kBGRA_8888_SkColorType,
                                        opaque ? kOpaque_SkAlphaType : kPremul_SkAlphaType);
    const SkPixmap map(info, pixels, stride);
    auto image = SkImages::RasterFromPixmap(map, nullptr, nullptr);
    if (!image)
    {
        return;
    }
    SkPaint paint;
    paint.setAlpha(alpha);
    impl_->canvas->drawImageRect(image, Impl::Rect(source), Impl::Rect(dest),
                                 SkSamplingOptions(SkFilterMode::kLinear), &paint,
                                 SkCanvas::kStrict_SrcRectConstraint);
}

NimRect WSSkiaSurface::Measure(const WSSkiaText& text, int width)
{
    auto paragraph = impl_->Layout(text, width);
    if (!paragraph)
    {
        return {};
    }
    return {0, 0, int(std::ceil(paragraph->getLongestLine())), int(std::ceil(paragraph->getHeight()))};
}

int WSSkiaSurface::PaintText(NimRect rect, const WSSkiaText& text, int scroll)
{
    if (rect.w < 1 || rect.h < 1)
    {
        return 0;
    }
    auto paragraph = impl_->Layout(text, rect.w);
    if (!paragraph)
    {
        return 0;
    }
    const auto height = int(std::ceil(paragraph->getHeight()));
    float x = float(rect.x);
    if (!text.wrap && !text.ellipsis)
    {
        x += (rect.w - paragraph->getLongestLine()) * (text.align == 1 ? .5f : text.align == 2 ? 1.f : 0.f);
    }
    const int y = rect.y + (text.vertical == 1   ? (rect.h - height) / 2
                            : text.vertical == 2 ? rect.h - height
                                                 : 0);
    if (text.clip)
    {
        Save(rect);
    }
    paragraph->paint(impl_->canvas, x, float(y - scroll));
    if (text.clip)
    {
        Restore();
    }
    return std::max(0, height - rect.h);
}

bool WSSkiaSurface::BeginPdf(int width, int height)
{
    if (width < 1 || height < 1 || !TextReady())
    {
        return false;
    }
    Detach();
    impl_->document = SkPDF::MakeDocument(&impl_->bytes);
    if (!impl_->document)
    {
        return false;
    }
    impl_->canvas = impl_->document->beginPage(float(width), float(height));
    impl_->flipped = false;
    impl_->height = height;
    return impl_->canvas != nullptr;
}

const uint8_t* WSSkiaSurface::FinishExport(size_t& length)
{
    length = 0;
    if (!impl_->canvas)
    {
        return nullptr;
    }
    impl_->canvas->restoreToCount(1);
    if (impl_->document)
    {
        impl_->canvas = nullptr;
        impl_->document->endPage();
        impl_->document->close();
        impl_->document.reset();
    }
    else
    {
        SkPixmap pixels;
        if (!impl_->canvas->peekPixels(&pixels) ||
            !SkPngEncoder::Encode(&impl_->bytes, pixels, SkPngEncoder::Options{}))
        {
            return nullptr;
        }
    }
    impl_->encoded = impl_->bytes.detachAsData();
    if (!impl_->encoded)
    {
        return nullptr;
    }
    length = impl_->encoded->size();
    return impl_->encoded->bytes();
}
