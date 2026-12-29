#include "WSMonitors.h"
#include <cstdlib>
#ifdef NIM_XRANDR
#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>
#endif

// 没有 RandR 1.5 时沿用 XCB 的屏幕和原始比例，不强制用户安装扩展。
std::vector<WSScreen> WSMonitors::Query(int screen)
{
    std::vector<WSScreen> result;
#ifdef NIM_XRANDR
    std::unique_ptr<Display, decltype(&XCloseDisplay)> display(XOpenDisplay(nullptr), XCloseDisplay);
    int major = 0, minor = 0, count = 0;
    if (!display || !XRRQueryVersion(display.get(), &major, &minor) || major * 10 + minor < 15 || screen < 0 ||
        screen >= ScreenCount(display.get()))
    {
        return result;
    }
    auto root = RootWindow(display.get(), screen);
    std::unique_ptr<XRRMonitorInfo, decltype(&XRRFreeMonitors)> list(
        XRRGetMonitors(display.get(), root, True, &count), XRRFreeMonitors);
    double configured = 0;
    if (auto* value = XGetDefault(display.get(), "Xft", "dpi"))
    {
        configured = std::strtod(value, nullptr) / 96.;
    }
    for (int i = 0; list && i < count; ++i)
    {
        const auto& monitor = list.get()[i];
        if (monitor.width <= 0 || monitor.height <= 0)
        {
            continue;
        }
        double scale = 1;
        if (configured >= .75 && configured <= 4)
        {
            scale = configured;
        }
        else if (monitor.mwidth > 0 && monitor.mheight > 0)
        {
            const double x = 25.4 * monitor.width / monitor.mwidth;
            const double y = 25.4 * monitor.height / monitor.mheight;
            if (x >= 110 && x <= 384 && std::abs(x - y) < x * .12)
            {
                scale = std::round(x / 24.) / 4.;
            }
        }
        WSScreen item{{monitor.x, monitor.y, monitor.width, monitor.height}, scale};
        if (monitor.primary)
        {
            result.insert(result.begin(), item);
        }
        else
        {
            result.push_back(item);
        }
    }
#endif
    return result;
}

WSScreen WSMonitors::Select(const std::vector<WSScreen>& displays, NimRect window, WSScreen fallback)
{
    int64_t best = 0;
    for (auto& display : displays)
    {
        const auto& r = display.pixels;
        const int w = std::min(window.Right(), r.Right()) - std::max(window.x, r.x);
        const int h = std::min(window.Bottom(), r.Bottom()) - std::max(window.y, r.y);
        if (w > 0 && h > 0 && int64_t(w) * h > best)
        {
            best = int64_t(w) * h;
            fallback = display;
        }
    }
    return fallback;
}
