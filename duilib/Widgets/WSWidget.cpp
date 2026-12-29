#include "WSWidget.h"
#include "WSMetadata.h"
#include "WSFoundation.h"
#include "WSOverlay.h"
#include <iomanip>
#include <sstream>
#include <limits>

std::wstring WSWidget::Get(const std::wstring& key, const std::wstring& fallback) const
{
    auto it = props_.find(key);
    return it == props_.end() ? fallback : it->second;
}

double WSWidget::Parse(const std::wstring& value, double fallback)
{
    std::wistringstream s(value);
    s.imbue(std::locale::classic());
    double v;
    if (!(s >> v) || !std::isfinite(v))
    {
        return fallback;
    }
    s >> std::ws;
    return s.eof() ? v : fallback;
}

double WSWidget::Number(const std::wstring& key, double fallback) const
{
    return Parse(Get(key), fallback);
}

int WSWidget::Integer(const std::wstring& key, int fallback) const
{
    return static_cast<int>(std::clamp(Number(key, fallback), -1e8, 1e8));
}

bool WSWidget::Flag(const std::wstring& key, bool fallback) const
{
    auto s = Get(key);
    return s.empty() ? fallback : s == L"true" || s == L"1";
}

std::wstring WSWidget::Format(double v, int precision)
{
    std::wostringstream s;
    s.imbue(std::locale::classic());
    s << std::fixed << std::setprecision(std::clamp(precision, 0, 10)) << v;
    return s.str();
}

std::vector<std::wstring> WSWidget::Split(const std::wstring& value, wchar_t separator)
{
    std::wistringstream s(value);
    std::vector<std::wstring> parts;
    for (std::wstring item; std::getline(s, item, separator);)
    {
        parts.push_back(item);
    }
    return parts;
}

uint32_t WSWidget::Color(const std::wstring& value, uint32_t fallback)
{
    if (value.empty())
    {
        return fallback;
    }
    auto hex = value.substr(value.front() == L'#' ? 1 : 0);
    if ((hex.size() != 6 && hex.size() != 8) ||
        hex.find_first_not_of(L"0123456789abcdefABCDEF") != std::wstring::npos)
    {
        return fallback;
    }
    return uint32_t(std::wcstoul(hex.c_str(), nullptr, 16)) | (hex.size() == 6 ? 0xff000000u : 0u);
}

uint32_t WSWidget::Mix(uint32_t a, uint32_t b, double f)
{
    f = std::clamp(f, 0., 1.);
    uint32_t result = 0;
    for (int shift = 0; shift < 32; shift += 8)
    {
        const auto x = (a >> shift) & 255, y = (b >> shift) & 255;
        result |= uint32_t(x * (1 - f) + y * f + .5) << shift;
    }
    return result;
}

void WSWidget::Appearance()
{
    theme = WSThemeManager::Current();
    if (Get(L"theme") == L"light")
    {
        theme = WSThemeManager::Palette(WSThemeType::FluentLight, WSDensity::Normal);
    }
    if (Get(L"theme") == L"ide")
    {
        theme = WSThemeManager::Palette(WSThemeType::IDE, WSDensity::Normal);
    }
    if (Get(L"theme") == L"minimal")
    {
        theme = WSThemeManager::Palette(WSThemeType::Minimal, WSDensity::Normal);
    }
    if (Get(L"theme") == L"dark")
    {
        theme = {0xff1e292e, 0xff253339, 0xff42545a, 0xffedf6f8, 0xffaac0c7,
                 0xff4dd3c0, 0xff244943, 0xffff868f, 0xffffc05e};
    }
    if (Get(L"theme") == L"business")
    {
        theme = {0xfff4f7fc, 0xffffffff, 0xffd4dfea, 0xff183156, 0xff536984, 0xff215fc6, 0xffe2edff};
    }
    if (Get(L"theme") == L"office")
    {
        theme = {0xffffffff, 0xffffffff, 0xffc7c7c7, 0xff303030, 0xff444444, 0xff2b579a, 0xffc6dcff};
    }
    if (Get(L"density") == L"compact")
    {
        theme.row = 24;
        theme.font = 12;
        theme.gap = 4;
    }
    if (Get(L"density") == L"comfortable")
    {
        theme.row = 38;
        theme.font = 15;
        theme.gap = 8;
    }
    theme.accent = Color(Get(L"accent"), theme.accent);
}

WSConnection WSWidget::BindHostProperties(HostProperty sync)
{
    auto callback = std::make_shared<HostProperty>(std::move(sync));
    hostProperty_ = callback;
    return WSConnection(
        [callback = std::move(callback)]() mutable
        {
            callback.reset();
        });
}

void WSWidget::Configure(WSProps p)
{
    if (!tracked_ && !weak_from_this().expired())
    {
        WSThemeManager::Track(weak_from_this());
        tracked_ = true;
    }
    // 批量配置只同步调用者显式提供且发生变化的字段。
    if (auto sync = hostProperty_.lock(); sync && *sync)
    {
        for (const auto& pair : p)
        {
            auto it = props_.find(pair.first);
            if (it == props_.end() || it->second != pair.second)
            {
                (*sync)(pair.first, pair.second);
            }
        }
    }
    props_ = std::move(p);
    Appearance();
    items = Split(Get(L"items"));
    text = Get(L"text");
    selected = std::clamp(Integer(L"index"), 0, std::max(0, int(items.size()) - 1));
    Load();
    InvalidateArrange();
}

void WSWidget::Set(const std::wstring& key, const std::wstring& value)
{
    auto keep = weak_from_this().lock();
    auto previous = props_.find(key);
    const bool different = previous == props_.end() || previous->second != value;
    props_[key] = value;
    if (different)
    {
        if (auto sync = hostProperty_.lock(); sync && *sync)
        {
            (*sync)(key, value);
        }
    }
    using Update = WSPropertyInfo::Update;
    auto field = WSMetadata::Property(tag, key);
    auto effect = field ? field->update : Update::Reload;
    if (key == L"theme" || key == L"density" || key == L"accent")
    {
        Appearance();
        effect = key == L"accent" ? Update::Paint : Update::Measure;
    }
    else if (UpdateProperty(key, value))
    {
        if (effect == Update::Reload)
        {
            effect = Update::Paint;
        }
    }
    else if (key == L"tooltip" || key == L"placeholder" || key == L"enabled" || key == L"icon" ||
             key == L"appearance" || key == L"radius")
    {
        effect = Update::Paint;
    }
    switch (effect)
    {
    case Update::Paint:
        InvalidatePaint(bounds_);
        break;
    case Update::Arrange:
        InvalidateArrange();
        break;
    case Update::Measure:
        InvalidateMeasure();
        break;
    case Update::Reload:
        Configure(props_);
        break;
    }
    if (different && (!listeners_.empty() || HasRoutes()))
    {
        Publish({L"property:" + key, -1, -1, Get(key)});
    }
}

void WSWidget::Arrange(NimRect bounds, size_t children)
{
    childCount_ = children;
    bounds_ = bounds;
}

void WSWidget::Paint(NimCanvas& p, bool hot, bool focused, bool enabled)
{
    if (bounds_.w <= 0 || bounds_.h <= 0)
    {
        return;
    }
    // auto 只在拿到实际绘图上下文后测量。尺寸未变时不请求下一轮布局。
    if (Get(L"layoutwidth") == L"auto" || Get(L"layoutheight") == L"auto" || Get(L"width") == L"auto" ||
        Get(L"height") == L"auto")
    {
        const auto& label = text.empty() ? Get(L"placeholder") : text;
        int width = 0, rows = 1;
        size_t start = 0;
        for (size_t i = 0; i <= label.size(); ++i)
        {
            if (i == label.size() || label[i] == L'\n')
            {
                width = std::max(width, p.Width(label.substr(start, i - start), theme.font));
                rows += i < label.size() ? 1 : 0;
                start = i + 1;
            }
        }
        width += theme.gap * 2 + (!Get(L"icon").empty() ? theme.row : 0);
        int height = std::max(theme.row, rows * (theme.font + 4) + theme.gap * 2);
        if (width != contentSize_.w || height != contentSize_.h)
        {
            contentSize_ = {0, 0, width, height};
            InvalidateMeasure();
        }
    }
    hot_ = hot;
    focused_ = focused;
    enabled_ = enabled && Flag(L"enabled", true) && (!command_ || command_->Enabled());
    p.Save(bounds_);
    p.Fill(bounds_, theme.surface);
    if (WSInspector::Enabled(window))
    {
        const auto start = WSClock::now();
        Draw(p);
        WSInspector::Record(*this, std::chrono::duration<double, std::micro>(WSClock::now() - start).count());
    }
    else
    {
        Draw(p);
    }
    if (focused && enabled_)
    {
        p.Stroke(bounds_, theme.accent);
    }
    if (!enabled_)
    {
        p.Fill(bounds_, (theme.panel & 0xffffffu) | 0x99000000u);
    }
    p.Restore();
}

void WSWidget::Refresh()
{
    if (invalidate)
    {
        invalidate();
    }
}

void WSWidget::InvalidatePaint(NimRect area)
{
    if (repaint)
    {
        repaint(area);
    }
    else
    {
        Refresh();
    }
}

void WSWidget::InvalidateArrange()
{
    if (arrange)
    {
        arrange();
    }
    else
    {
        Refresh();
    }
}

void WSWidget::InvalidateMeasure()
{
    if (measure)
    {
        measure();
        return;
    }
    InvalidateArrange();
}

void WSWidget::Emit(const std::wstring& action, int index, const std::wstring& value, int column, double low,
                    double high)
{
    pending_.push_back({action, index, column, value, low, high});
}

// 先完成状态变更再发通知，允许回调切换页面并释放原宿主。
bool WSWidget::Input(WSInput e)
{
    if ((!Flag(L"visible", true) || !Flag(L"enabled", true) || (command_ && !command_->Enabled())) &&
        e.type != WSType::Cancel && e.type != WSType::Blur)
    {
        return false;
    }
    auto keep = weak_from_this().lock();
    if (e.type == WSType::Leave || e.type == WSType::Cancel)
    {
        mouseX_ = mouseY_ = -1;
    }
    else if (e.type != WSType::Key && e.type != WSType::Blur)
    {
        mouseX_ = e.x;
        mouseY_ = e.y;
    }
    bool used = HandleInput(e);
    auto notices = std::move(pending_);
    pending_.clear();
    // 叶子控件收到鼠标移动时只重画自己，容器拖动仍要重新安排子控件。
    if (childCount_ || tag == L"WSTabBar")
    {
        Refresh();
    }
    else
    {
        InvalidatePaint(bounds_);
    }
    for (const auto& change : notices)
    {
        Publish(change);
        // 回调可能关闭页面。只剩本函数持有控件时，不再发送后续通知。
        if (keep && keep.use_count() == 1)
        {
            break;
        }
    }
    return used;
}

void WSWidget::Label(NimCanvas& p, NimRect r, const std::wstring& s, uint32_t ink, int align, bool bold) const
{
    if (r.w > 0 && r.h > 0)
    {
        p.Text(r, s, ink ? ink : theme.ink, theme.font, align, bold);
    }
}

void WSWidget::Button(NimCanvas& p, NimRect r, const std::wstring& s, bool active) const
{
    if (r.w <= 0 || r.h <= 0)
    {
        return;
    }
    if (active || r.Has(mouseX_, mouseY_))
    {
        p.Fill(r, active ? theme.tint : Mix(theme.surface, theme.tint, .6));
    }
    Label(p, r.Inset(3, 0), s, active ? theme.accent : theme.ink, 1, active);
    if (active)
    {
        p.Fill({r.x, r.Bottom() - 2, r.w, 2}, theme.accent);
    }
}

// 用相同的线段和圆头绘制勾号，不受字体回退或字符基线影响。
void WSWidget::CheckMark(NimCanvas& p, int x, int y, uint32_t color) const
{
    p.Line(x - 4, y, x - 1, y + 3, color, 2);
    p.Line(x - 1, y + 3, x + 4, y - 3, color, 2);
    Dot(p, x - 4, y, 1, color);
    Dot(p, x - 1, y + 3, 1, color);
    Dot(p, x + 4, y - 3, 1, color);
}

void WSWidget::CheckBox(NimCanvas& p, NimRect area, bool checked, bool hover) const
{
    if (area.w < 16 || area.h < 16)
    {
        return;
    }
    const int x = area.x + area.w / 2;
    const int y = area.y + area.h / 2;
    const auto square = [&](int half, int radius, uint32_t ink)
    {
        const int offset = half - radius;
        p.Fill({x - offset, y - half, offset * 2, half * 2}, ink);
        p.Fill({x - half, y - offset, half * 2, offset * 2}, ink);
        for (int dx : {-offset, offset})
        {
            for (int dy : {-offset, offset})
            {
                Dot(p, x + dx, y + dy, radius, ink);
            }
        }
    };
    if (hover)
    {
        square(10, 5, Mix(theme.surface, theme.accent, .18));
    }
    if (!checked)
    {
        square(8, 4, hover ? theme.accent : Mix(theme.line, theme.muted, .40));
        square(7, 3, theme.surface);
        return;
    }
    const auto fill = hover ? Mix(theme.accent, theme.ink, .12) : theme.accent;
    square(8, 4, fill);
    const int light = 299 * ((fill >> 16) & 255) + 587 * ((fill >> 8) & 255) + 114 * (fill & 255);
    CheckMark(p, x, y, light > 155000 ? 0xff10243b : 0xffffffff);
}

void WSWidget::Dot(NimCanvas& p, int x, int y, int r, uint32_t color) const
{
    if (r > 0)
    {
        p.Arc(x, y, r, 0, 6.283185307179586, color);
    }
}

void WSWidget::Rule(NimCanvas& p, NimRect r, double f, uint32_t color) const
{
    p.Fill(r, theme.line);
    r.w = int(std::round(r.w * std::clamp(f, 0., 1.)));
    p.Fill(r, color);
}
