#include "StdAfx.h"
#include "WSHost.h"
#ifdef NIM_WITH_SKIA
#include "duilib/Platform/Skia/Win32Context.h"
#endif
#include <shellapi.h>
#include <set>
#include <cmath>
#undef max
#undef min

// Windows 渲染器把逻辑坐标映射到已有的双缓冲 DC，继承窗口当前的剪裁区域。
class WSCanvas final : public NimCanvas
{
  public:
    WSCanvas(HDC dc, float scale) : g_(dc)
    {
        g_.ScaleTransform(scale, scale);
        g_.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g_.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    }
    void Save(NimRect r) override
    {
        states_.push_back(g_.Save());
        g_.SetClip(Gdiplus::Rect(r.x, r.y, std::max(0, r.w), std::max(0, r.h)), Gdiplus::CombineModeIntersect);
    }
    void Restore() override
    {
        if (!states_.empty()) {
            g_.Restore(states_.back());
            states_.pop_back();
        }
    }
    void Fill(NimRect r, uint32_t color) override
    {
        if (r.w <= 0 || r.h <= 0)
            return;
        Gdiplus::SolidBrush brush(color);
        g_.FillRectangle(&brush, r.x, r.y, r.w, r.h);
    }
    void Line(int x, int y, int x2, int y2, uint32_t c, int w) override
    {
        Gdiplus::Pen pen(c, float(w));
        g_.DrawLine(&pen, x, y, x2, y2);
    }
    void Arc(int x, int y, int radius, double start, double sweep, uint32_t c) override
    {
        Gdiplus::SolidBrush brush(c);
        g_.FillPie(&brush, x - radius, y - radius, radius * 2, radius * 2, float(start * 57.2957795),
                   float(sweep * 57.2957795));
    }
    int Width(const std::wstring& s, int size, bool bold) override
    {
        Gdiplus::Font font(L"Microsoft YaHei UI", float(size), bold ? 1 : 0, Gdiplus::UnitPixel);
        Gdiplus::RectF r;
        g_.MeasureString(s.c_str(), int(s.size()), &font, Gdiplus::PointF(),
                         Gdiplus::StringFormat::GenericTypographic(), &r);
        return int(std::ceil(r.Width));
    }
    void Text(NimRect r, const std::wstring& s, uint32_t c, int size, int align, bool bold) override
    {
        if (r.w <= 0 || r.h <= 0 || s.empty())
            return;
        Gdiplus::Font font(L"Microsoft YaHei UI", float(size), bold ? 1 : 0, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush brush(c);
        Gdiplus::StringFormat f(Gdiplus::StringFormat::GenericTypographic());
        f.SetAlignment(Gdiplus::StringAlignment(align));
        f.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        f.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        f.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        g_.DrawString(s.c_str(), int(s.size()), &font,
                      Gdiplus::RectF(float(r.x), float(r.y), float(r.w), float(r.h)), &f, &brush);
    }
    int Paragraph(NimRect r, const std::wstring& s, uint32_t c, int scroll) override
    {
        Gdiplus::Font font(L"Microsoft YaHei UI", 14.f, 0, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush brush(c);
        Gdiplus::RectF area(float(r.x), float(r.y - scroll), float(r.w), 100000.f), measured;
        Save(r);
        g_.MeasureString(s.c_str(), int(s.size()), &font, area, nullptr, &measured);
        g_.DrawString(s.c_str(), int(s.size()), &font, area, nullptr, &brush);
        Restore();
        return std::max(0, int(std::ceil(measured.Height)) - r.h);
    }
    void Pixels(NimRect r, const uint32_t* bgra, int w, int h) override
    {
        if (!bgra || w <= 0 || h <= 0 || r.w <= 0 || r.h <= 0)
            return;
        Gdiplus::Bitmap image(w, h, w * 4, PixelFormat32bppPARGB,
                              reinterpret_cast<BYTE*>(const_cast<uint32_t*>(bgra)));
        g_.DrawImage(&image, r.x, r.y, r.w, r.h);
    }

  private:
    Gdiplus::Graphics g_;
    std::vector<Gdiplus::GraphicsState> states_;
};

WSHost::WSHost(std::shared_ptr<WSWidget> widget) : widget_(std::move(widget))
{
    widget_->invalidate = [this] {
        // 独立页签条没有子控件，关闭和重新打开页签时也要重新计算命中区域。
        arrange_ = GetCount() != 0 || widget_->tag == L"WSTabBar";
        if (GetWindow())
            Invalidate();
    };
    widget_->copy = [this](const auto& s) {
        CopyText(s);
    };
}

WSHost::~WSHost()
{
    timer_.Cancel();
    widget_->invalidate = {};
    widget_->copy = {};
    widget_->window = 0;
}

void WSHost::SetAttribute(const std::wstring& name, const std::wstring& value)
{
    static const std::set<std::wstring> standard = {
        L"name",     L"class",     L"width",  L"height",  L"minwidth", L"minheight",
        L"maxwidth", L"maxheight", L"margin", L"visible", L"enabled",  L"tooltip",
        L"halign",   L"valign",    L"float",  L"padding", L"bkcolor"};
    if (standard.count(name))
        ui::Box::SetAttribute(name, value);
    else if (initialized_)
        widget_->Set(name, value);
    else
        attributes_[name] = value;
}

void WSHost::FinishAttributes()
{
    if (initialized_)
        return;
    initialized_ = true;
    widget_->Configure(std::move(attributes_));
}

void WSHost::SetPos(ui::UiRect r)
{
    ui::Control::SetPos(r);
    ArrangeSlots();
}

void WSHost::SetInternVisible(bool visible)
{
    ui::Control::SetInternVisible(visible);
    if (IsVisible()) {
        arrange_ = true;
        return;
    }
    for (int i = 0; i < GetCount(); ++i)
        GetItemAt(i)->SetInternVisible(false);
}

void WSHost::ArrangeSlots()
{
    FinishAttributes();
    arrange_ = false;
    auto r = GetPos();
    double scale = std::max(1u, ui::DpiManager::GetInstance()->GetScale()) / 100.;
    widget_->scale = scale;
    widget_->window = GetWindow() ? reinterpret_cast<uintptr_t>(GetWindow()->GetHWND()) : 0;
    if (widget_->window && widget_->tag == L"WSFileDrop")
        DragAcceptFiles(GetWindow()->GetHWND(), TRUE);
    auto logical = [scale](int v) {
        return int(std::round(v / scale));
    };
    auto pixel = [scale](int v) {
        return int(std::round(v * scale));
    };
    widget_->Arrange({logical(r.left), logical(r.top), logical(r.right) - logical(r.left),
                      logical(r.bottom) - logical(r.top)},
                     GetCount());
    for (int i = 0; i < GetCount(); ++i) {
        auto a = widget_->Slot(i);
        ui::UiRect target{0, 0, 0, 0};
        if (a.w > 0 && a.h > 0)
            target = {pixel(a.x), pixel(a.y), pixel(a.Right()), pixel(a.Bottom())};
        auto* child = GetItemAt(i);
        const bool show = IsVisible() && a.w > 0 && a.h > 0;
        // 已显示的容器不再逐层打开其余页签。重新显示时即使尺寸相同也要恢复子布局。
        const bool wasVisible = child->IsVisible();
        if (wasVisible != show)
            child->SetInternVisible(show);
        auto before = child->GetPos();
        if (show && (!wasVisible || !::EqualRect(&target, &before)))
            child->SetPos(target);
    }
}

void WSHost::Paint(ui::IRenderContext* dc, const ui::UiRect&)
{
    if (arrange_)
        ArrangeSlots();
#ifdef NIM_WITH_SKIA
    auto* context = dynamic_cast<WSWinSkiaContext*>(dc);
    auto* canvas = context ? context->Begin(float(widget_->scale)) : nullptr;
    if (canvas)
        widget_->Paint(*canvas, hover_, IsFocused(), IsEnabled());
    else
#endif
    {
        WSCanvas p(dc->GetDC(), float(widget_->scale));
        widget_->Paint(p, hover_, IsFocused(), IsEnabled());
    }
    if (widget_->Animated() && !ticking_) {
        ticking_ = true;
        ui::TimerManager::GetInstance()->AddCancelableTimer(
            timer_.GetWeakFlag(), nbase::Bind(&WSHost::Tick, this), 32, ui::TimerManager::REPEAT_FOREVER);
    }
}

void WSHost::Tick()
{
    auto w = widget_;
    if (!w->Animated() || !IsVisible()) {
        timer_.Cancel();
        ticking_ = false;
        return;
    }
    if (w->Tick(WSWidget::WSClock::now()))
        w->Refresh();
}

void WSHost::CopyText(const std::wstring& value)
{
    if (!OpenClipboard(GetWindow()->GetHWND()))
        return;
    const size_t bytes = (value.size() + 1) * sizeof(wchar_t);
    auto memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (auto* dest = GlobalLock(memory)) {
        memcpy(dest, value.c_str(), bytes);
        GlobalUnlock(memory);
        EmptyClipboard();
        if (SetClipboardData(CF_UNICODETEXT, memory))
            memory = nullptr;
    }
    if (memory)
        GlobalFree(memory);
    CloseClipboard();
}

std::wstring WSHost::PasteText()
{
    std::wstring s;
    if (OpenClipboard(GetWindow()->GetHWND())) {
        auto data = GetClipboardData(CF_UNICODETEXT);
        if (auto* ptr = GlobalLock(data)) {
            s = static_cast<const wchar_t*>(ptr);
            GlobalUnlock(data);
        }
        CloseClipboard();
    }
    return s;
}

void WSHost::HandleMessage(ui::EventArgs& e)
{
    if (!IsVisible() || !IsEnabled())
        return;
    using T = WSInput::Type;
    using K = WSInput::Key;
    auto w = widget_;
    WSInput input{T::Key};
    auto pt = e.ptMouse;
    auto offset = GetScrollOffset();
    pt.x += offset.x;
    pt.y += offset.y;
    input.x = int(std::floor((pt.x + .5) / w->scale));
    input.y = int(std::floor((pt.y + .5) / w->scale));
    input.ctrl = ::GetKeyState(VK_CONTROL) < 0;
    input.shift = ::GetKeyState(VK_SHIFT) < 0;
    switch (e.Type) {
    case ui::kEventMouseButtonDown:
        input.type = T::Press;
        break;
    case ui::kEventMouseButtonUp:
        input.type = T::Release;
        break;
    case ui::kEventMouseMove:
        input.type = T::Move;
        break;
    case ui::kEventMouseLeave:
        input.type = T::Leave;
        break;
    case ui::kEventMouseRightButtonUp:
        input.type = T::Context;
        break;
    case ui::kEventInternalDoubleClick:
        input.type = T::Double;
        break;
    case ui::kEventMouseScrollWheel:
        input.type = T::Wheel;
        input.delta = int(e.wParam) > 0 ? -1 : 1;
        break;
    case ui::kEventKillFocus:
        input.type = T::Blur;
        break;
    case ui::kEventChar:
        if (e.chKey < 32 || input.ctrl)
            return;
        input.text.assign(1, wchar_t(e.chKey));
        break;
    case ui::kEventKeyDown:
        switch (e.chKey) {
        case VK_LEFT:
            input.key = K::Left;
            break;
        case VK_RIGHT:
            input.key = K::Right;
            break;
        case VK_UP:
            input.key = K::Up;
            break;
        case VK_DOWN:
            input.key = K::Down;
            break;
        case VK_HOME:
            input.key = K::Home;
            break;
        case VK_END:
            input.key = K::End;
            break;
        case VK_BACK:
            input.key = K::Back;
            break;
        case VK_DELETE:
            input.key = K::Delete;
            break;
        case VK_ESCAPE:
            input.key = K::Escape;
            break;
        case VK_RETURN:
            input.key = K::Enter;
            break;
        case VK_SPACE:
            input.key = K::Space;
            break;
        case 'C':
            if (input.ctrl)
                input.key = K::Copy;
            break;
        case 'A':
            if (input.ctrl)
                input.key = K::SelectAll;
            break;
        case 'V':
            if (input.ctrl) {
                input.key = K::Paste;
                input.text = PasteText();
            }
            break;
        default:
            return ui::Box::HandleMessage(e);
        }
        break;
    default:
        return ui::Box::HandleMessage(e);
    }
    if (input.type == T::Move)
        hover_ = true;
    if (input.type == T::Leave)
        hover_ = false;
    if (!w->Input(input) && w->window && (input.type == T::Wheel || input.type == T::Blur))
        ui::Box::HandleMessage(e);
}
