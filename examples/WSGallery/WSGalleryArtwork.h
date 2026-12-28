#pragma once
#include "duilib/Widgets/WSViewer.h"

// 示例中的插图完全由内存生成，便于比较不同渲染后端的色彩、线条和缩放。
class WSGalleryArtwork final
{
  public:
    static constexpr uint32_t ink = 0xff192942, muted = 0xff65758d, accent = 0xff465fd2, navy = 0xff122139;
    static constexpr uint32_t white = 0xffffffff, paper = 0xfff2f5fa;

    static uint32_t Blend(uint32_t a, uint32_t b, double amount)
    {
        uint32_t color = 0xff000000;
        amount = std::clamp(amount, 0., 1.);
        for (int bit : {0, 8, 16})
        {
            const int x = (a >> bit) & 255, y = (b >> bit) & 255;
            color |= uint32_t(std::round(x + (y - x) * amount)) << bit;
        }
        return color;
    }

    static void Circle(NimCanvas& p, int x, int y, int radius, uint32_t color)
    {
        p.Arc(x, y, radius, 0., 6.283185307179586, color);
    }

    static void Brand(NimCanvas& p, NimRect r)
    {
        p.Fill(r, navy);
        const int x = r.x + 24, y = r.y + r.h / 2;
        // 三条折线组成标志，线段端点在高 DPI 下仍连续。
        p.Line(x, y + 11, x, y - 10, 0xff8ce5db, 6);
        p.Line(x, y - 10, x + 19, y + 10, 0xff8ce5db, 6);
        p.Line(x + 19, y + 10, x + 19, y - 11, 0xff818fff, 6);
        Circle(p, x + 28, y - 10, 3, 0xff8ce5db);
        p.Text({x + 43, r.y, r.w - 75, r.h}, L"NIM UI", white, 20, 0, true);
        p.Fill({r.x + 20, r.Bottom() - 1, r.w - 40, 1}, 0xff2a3c56);
    }

    static void Platform(NimCanvas& p, NimRect r)
    {
        p.Fill(r, white);
#ifdef _WIN32
        const auto os = L"Windows";
#else
        const auto os = L"Linux";
#endif
        const int cy = r.y + r.h / 2;
        Circle(p, r.x + 9, cy, 4, 0xff0ca58c);
        p.Text({r.x + 20, r.y, 65, r.h}, os, ink, 13, 0, true);
        p.Fill({r.x + 90, cy - 7, 1, 14}, 0xffd8dfeb);
        p.Text({r.x + 105, r.y, r.w - 105, r.h}, L"渲染器", muted, 13);
    }

    static void Rail(NimCanvas& p, NimRect r, bool searching)
    {
        p.Fill(r, navy);
        p.Fill({r.x + 9, r.y, r.w - 18, 1}, 0xff30415a);
        p.Text({r.x + 12, r.y + 15, r.w - 20, 22}, L"键盘操作", 0xffb6c6dd, 12, 0, true);
        p.Text({r.x + 12, r.y + 43, r.w - 20, 22}, searching ? L"↑ ↓      选择控件" : L"↑ ↓      切换分类",
               0xffa3b6d3, 13);
        p.Text({r.x + 12, r.y + 70, r.w - 20, 22}, searching ? L"Enter    打开示例" : L"Tab    切换焦点",
               0xffa3b6d3, 13);
    }

    // 横幅右半区的曲面由前后两组等距曲线组成。
    static void Cover(NimCanvas& p, NimRect r)
    {
        for (int i = 0; i < r.w; ++i)
        {
            p.Fill({r.x + i, r.y, 1, r.h}, Blend(0xff192b58, 0xff373d95, double(i) / r.w));
        }
        for (int i = 0; i < 19; ++i)
        {
            for (int j = 0; j < 5; ++j)
            {
                Circle(p, r.x + r.w * 54 / 100 + i * 28, r.y + 15 + j * 28, 1, 0x4491bcff);
            }
        }
        for (int layer = 0; layer < 34; ++layer)
        {
            const double t = layer / 33.;
            auto color = Blend(0xff9992ff, 0xff52e6cf, t);
            auto point = [&](int x)
            {
                const double u = double(x) / r.w;
                return r.y + int(r.h * (.62 + .38 * t + .34 * std::sin(11 * u - 2.2 * t) -
                                        .68 * std::exp(-std::pow((u - .71 - .14 * t) / .098, 2)) +
                                        .13 * std::sin(20 * u + 1.4 * t)));
            };
            const int base = r.w * 37 / 100;
            int last = point(base);
            for (int i = base + 4; i < r.w + 4; i += 4)
            {
                int y = point(i);
                int a = std::clamp((i - base) * 158 / (r.w / 6 + 1), 0, 158);
                p.Line(r.x + i - 4, last, r.x + i, y, (color & 0xffffffu) | (uint32_t(a) << 24), 1);
                last = y;
            }
        }
        const int x = r.x + 28;
        p.Text({x, r.y + 18, r.w - 60, 24}, L"WS   /   COMPONENTS", 0xff9edcfe, 12, 0, true);
        const auto count = std::to_wstring(WSWidget::Tags().size());
        p.Text({x, r.y + 49, r.w - 50, 38}, count + L" 种控件，16 组交互示例", white, 26, 0, true);
        p.Text({x, r.y + 99, r.w - 56, 28}, L"拖动范围滑块，或在右侧选择颜色，观察曲线变化。", 0xffd6e1fa, 14);
    }

    // 可缩放的多层山景，用同一构图对比四套调色。
    static WSViewer::WSImage Landscape(int variant)
    {
        static const uint32_t palettes[][5] = {{0xff374584, 0xffed999e, 0xffffd894, 0xff764b71, 0xff19284c},
                                               {0xff265386, 0xff70bed2, 0xfff9e6c4, 0xff418487, 0xff123849},
                                               {0xff745592, 0xffd58aae, 0xfffee1bb, 0xff975a92, 0xff382f63},
                                               {0xff17365d, 0xff467ca7, 0xffc2e3e6, 0xff2b6486, 0xff0a213b},
                                               {0xffe38b62, 0xfff5b257, 0xffffedb9, 0xffad6254, 0xff492b4a}};
        static const wchar_t* labels[] = {L"暮色", L"清晨", L"晚霞", L"月光", L"日落"};
        auto c = palettes[variant];
        WSViewer::WSImage image;
        image.width = 720;
        image.height = 480;
        image.caption = labels[variant];
        image.pixels.resize(size_t(image.width) * image.height);
        for (int x = 0; x < image.width; ++x)
        {
            double u = double(x) / image.width;
            double ridges[5];
            for (int k = 0; k < 5; ++k)
            {
                double phase = u * 7.8 + 1.73 * k;
                ridges[k] = .48 + .069 * k + .085 * std::sin(phase) + .04 * std::sin(phase * 2.6) +
                            .014 * std::sin(phase * 8.3) + .006 * std::cos(phase * 28.1);
            }
            for (int y = 0; y < image.height; ++y)
            {
                double v = double(y) / image.height;
                uint32_t color = Blend(c[0], c[1], v / .52);
                if (v > .47)
                {
                    color = Blend(c[1], c[2], (v - .47) * 8);
                }
                if ((x - 458) * (x - 458) + (y - 164) * (y - 164) < 43 * 43)
                {
                    color = 0xfffff2d2;
                }
                for (int k = 0; k < 5; ++k)
                {
                    if (v > ridges[k])
                    {
                        color = Blend(c[3], c[4], k / 4.);
                    }
                }
                if (v > .74)
                {
                    double w = (v - .74) / .26;
                    color = Blend(c[3], c[4], .24 + .65 * w);
                    double ripple =
                        std::sin(155 * u + 2 * std::sin(y * .3) + y * 39.) + .5 * std::cos(37 * u + y);
                    if (std::abs(u - .636) < (.016 + w * .14) * std::max(0., ripple))
                    {
                        color = Blend(color, c[2], .88 - w * .68);
                    }
                    if (u < .38 * w + .02 * std::sin(y * .3) || u > 1. - .26 * w)
                    {
                        color = c[4];
                    }
                }
                image.pixels[size_t(y) * image.width + x] = color;
            }
        }
        return image;
    }

    static void Waves(NimCanvas& p, NimRect r, double amplitude, double phase, int lines, double lower,
                      double upper, uint32_t color)
    {
        p.Fill(r, navy);
        for (int x = 0; x < r.w; x += 32)
        {
            p.Fill({r.x + x, r.y, 1, r.h}, 0xff20324c);
        }
        for (int y = 0; y < r.h; y += 32)
        {
            p.Fill({r.x, r.y + y, r.w, 1}, 0xff20324c);
        }
        int start = r.x + int(r.w * lower), end = r.x + int(r.w * upper);
        p.Fill({start, r.y, end - start, r.h}, 0x182d9ac5);
        for (int i = 0; i < lines; ++i)
        {
            double t = double(i) / std::max(1, lines - 1);
            auto point = [&](int x)
            {
                auto u = double(x) / std::max(1, r.w);
                return r.y + int(r.h * (.5 + (t - .5) * .32 +
                                        amplitude * (.23 * std::sin(8 * u + 3 * t + phase) +
                                                     .085 * std::cos(19 * u - 2 * t))));
            };
            int last = point(0);
            for (int x = 2; x < r.w; x += 2)
            {
                int y = point(x);
                auto shade = Blend(0xff8295fc, color, t);
                if (r.x + x < start || r.x + x > end)
                {
                    shade = Blend(navy, shade, .28);
                }
                p.Line(r.x + x - 2, last, r.x + x, y, shade, 2);
                last = y;
            }
        }
        for (int x : {start, end})
        {
            p.Fill({x, r.y, 1, r.h}, 0xa0c7e3fb);
        }
    }
};
