#include "WSChartStorage.h"
#ifdef NIM_WITH_SKIA
#include "duilib/Platform/Skia/Canvas.h"
#endif
#include <codecvt>
#include <iomanip>
#include <locale>
#include <sstream>

// 图表只使用矢量图元。导出时沿用同一套布局和坐标变换。
class WSSvgCanvas final : public NimCanvas
{
  public:
    WSSvgCanvas(int width, int height)
    {
        out_.imbue(std::locale::classic());
        out_ << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width << "\" height=\"" << height
             << "\">\n";
    }

    std::string Finish() const
    {
        return out_.str() + "</svg>\n";
    }

    void Save(NimRect r) override
    {
        ++id_;
        out_ << "<defs><clipPath id=\"c" << id_ << "\"><rect ";
        Rect(r);
        out_ << "/></clipPath></defs><g clip-path=\"url(#c" << id_ << ")\">\n";
    }

    void Restore() override
    {
        out_ << "</g>\n";
    }

    void Fill(NimRect r, uint32_t color) override
    {
        if (r.w <= 0 || r.h <= 0)
        {
            return;
        }
        out_ << "<rect ";
        Rect(r);
        Paint(color);
        out_ << "/>\n";
    }

    void Line(int x, int y, int x2, int y2, uint32_t color, int w) override
    {
        out_ << "<line x1=\"" << x << "\" y1=\"" << y << "\" x2=\"" << x2 << "\" y2=\"" << y2
             << "\" stroke-width=\"" << w << "\" ";
        Paint(color, "stroke");
        out_ << "/>\n";
    }

    void Arc(int x, int y, int radius, double start, double sweep, uint32_t color) override
    {
        if (radius <= 0 || sweep <= 0)
        {
            return;
        }
        if (sweep >= 6.2831853)
        {
            out_ << "<circle cx=\"" << x << "\" cy=\"" << y << "\" r=\"" << radius << "\" ";
        }
        else
        {
            out_ << "<path d=\"M " << x << ' ' << y << " L " << x + radius * std::cos(start) << ' '
                 << y + radius * std::sin(start) << " A " << radius << ' ' << radius << " 0 "
                 << int(sweep > 3.14159265) << " 1 " << x + radius * std::cos(start + sweep) << ' '
                 << y + radius * std::sin(start + sweep) << " Z\" ";
        }
        Paint(color);
        out_ << "/>\n";
    }

    int Width(const std::wstring& text, int size, bool) override
    {
        int width = 0;
        for (auto ch : text)
        {
            width += ch < 128 ? size * 3 / 5 : size;
        }
        return width;
    }

    void Text(NimRect r, const std::wstring& s, uint32_t color, int size, int align, bool bold) override
    {
        const char* anchor = align == 1 ? "middle" : align == 2 ? "end" : "start";
        Save(r);
        out_ << "<text x=\"" << r.x + r.w * align / 2 << "\" y=\"" << r.y + r.h / 2
             << "\" dominant-baseline=\"central\" text-anchor=\"" << anchor
             << "\" font-family=\"sans-serif\" font-size=\"" << size << "\" font-weight=\""
             << (bold ? 700 : 400) << "\" ";
        Paint(color);
        out_ << '>' << Escape(s) << "</text>\n";
        Restore();
    }

    int Paragraph(NimRect r, const std::wstring& s, uint32_t color, int) override
    {
        Text(r, s, color, 13, 0, false);
        return 0;
    }

    void Pixels(NimRect, const uint32_t*, int, int) override
    {
    }

  private:
    std::ostringstream out_;
    int id_ = 0;

    void Rect(NimRect r)
    {
        out_ << "x=\"" << r.x << "\" y=\"" << r.y << "\" width=\"" << std::max(0, r.w) << "\" height=\""
             << std::max(0, r.h) << "\" ";
    }

    void Paint(uint32_t color, const char* attribute = "fill")
    {
        out_ << attribute << "=\"#" << std::hex << std::setw(6) << std::setfill('0') << (color & 0xffffffu)
             << std::dec << "\" opacity=\"" << (color >> 24) / 255.0 << "\"";
    }

    static std::string Escape(const std::wstring& text)
    {
#ifdef _WIN32
        std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> utf8;
#else
        std::wstring_convert<std::codecvt_utf8<wchar_t>> utf8;
#endif
        std::string result;
        for (auto ch : utf8.to_bytes(text))
        {
            switch (ch)
            {
            case '<':
                result += "&lt;";
                break;
            case '>':
                result += "&gt;";
                break;
            case '&':
                result += "&amp;";
                break;
            default:
                if (static_cast<unsigned char>(ch) >= 32)
                {
                    result += ch;
                }
            }
        }
        return result;
    }
};

std::string WSChart::ExportSvg(int width, int height)
{
    if (width < 80 || height < 80 || width > 32768 || height > 32768)
    {
        return {};
    }

    WSSvgCanvas canvas(width, height);
    PaintExport(canvas, width, height);
    return canvas.Finish();
}

// 各种输出格式使用同一组坐标、图例和当前可见区，不影响正在交互的控件。
void WSChart::PaintExport(NimCanvas& canvas, int width, int height) const
{
    WSChart chart;
    chart.props_ = props_;
    chart.theme = theme;
    *chart.data_ = *data_;
    chart.lineWidth_ = lineWidth_;
    chart.FitAxes();
    chart.SetView(view_);
    chart.Arrange({0, 0, width, height}, 0);
    chart.Paint(canvas, false, false, true);
}

std::vector<uint8_t> WSChart::ExportPng(int width, int height) const
{
    return ExportDocument(width, height, false);
}

std::vector<uint8_t> WSChart::ExportPdf(int width, int height) const
{
    return ExportDocument(width, height, true);
}

std::vector<uint8_t> WSChart::ExportDocument(int width, int height, bool pdf) const
{
#ifdef NIM_WITH_SKIA
    if (width < 80 || height < 80 || width > 32768 || height > 32768 ||
        (!pdf && size_t(width) * height > 33554432))
    {
        return {};
    }
    std::vector<uint32_t> pixels;
    WSSkiaCanvas canvas;
    auto& surface = canvas.Surface();
    if (pdf)
    {
        if (!surface.BeginPdf(width, height))
        {
            return {};
        }
    }
    else
    {
        pixels.resize(size_t(width) * height);
        if (!surface.Attach(pixels.data(), width, height, size_t(width) * 4, false))
        {
            return {};
        }
    }
    surface.Begin(1, 0, 0, nullptr, 0);
    PaintExport(canvas, width, height);
    size_t length = 0;
    const auto* bytes = surface.FinishExport(length);
    if (bytes && length)
    {
        return std::vector<uint8_t>(bytes, bytes + length);
    }
#endif
    return {};
}
