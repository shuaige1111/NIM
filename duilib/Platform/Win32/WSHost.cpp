#include "StdAfx.h"
#include "WSHost.h"
#include "duilib/Widgets/WSText.h"
#include <imm.h>
#include "WSDpiScope.h"
#include "duilib/Widgets/WSApplication.h"
#include "duilib/Widgets/WSCanvasEditor.h"
#include "duilib/Widgets/WSOverlay.h"
#include <windowsx.h>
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
        if (!states_.empty())
        {
            g_.Restore(states_.back());
            states_.pop_back();
        }
    }
    void Fill(NimRect r, uint32_t color) override
    {
        if (r.w <= 0 || r.h <= 0)
        {
            return;
        }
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
        {
            return;
        }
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
        {
            return;
        }
        Gdiplus::Bitmap image(w, h, w * 4, PixelFormat32bppPARGB,
                              reinterpret_cast<BYTE*>(const_cast<uint32_t*>(bgra)));
        g_.DrawImage(&image, r.x, r.y, r.w, r.h);
    }

  private:
    Gdiplus::Graphics g_;
    std::vector<Gdiplus::GraphicsState> states_;
};

// 同一界面线程的动画共用一个定时器，最后一个控件停止后取消唤醒。
class WSAnimationTimer final
{
  public:
    static WSAnimationTimer& Current()
    {
        static thread_local WSAnimationTimer timer;
        return timer;
    }

    void Watch(WSHost* host)
    {
        if (active_.emplace(host, host->Widget()).second && active_.size() == 1)
        {
            ui::TimerManager::GetInstance()->AddCancelableTimer(
                timer_.GetWeakFlag(),
                [this]
                {
                    Tick();
                },
                32, ui::TimerManager::REPEAT_FOREVER);
        }
    }

    void Remove(WSHost* host)
    {
        if (active_.erase(host) && active_.empty())
        {
            timer_.Cancel();
        }
    }

  private:
    nbase::WeakCallbackFlag timer_;
    std::map<WSHost*, std::weak_ptr<WSWidget>> active_;

    void Tick()
    {
        // Tick 里可能关闭窗口，下一项必须确认仍在活动表中。
        const auto snapshot = active_;
        const auto now = WSWidget::WSClock::now();
        for (const auto& pair : snapshot)
        {
            auto entry = active_.find(pair.first);
            auto widget = pair.second.lock();
            if (entry == active_.end() || !widget || entry->second.lock() != widget)
            {
                continue;
            }
            if (!pair.first->IsVisible() || !widget->Animated())
            {
                Remove(pair.first);
                continue;
            }
            if (widget->Tick(now))
            {
                widget->InvalidatePaint(widget->Bounds());
            }
        }
    }
};

WSHost::WSHost(std::shared_ptr<WSWidget> widget) : widget_(std::move(widget))
{
    widget_->invalidate = [this]
    {
        // 独立页签条没有子控件，关闭和重新打开页签时也要重新计算命中区域。
        arrange_ = GetCount() != 0 || widget_->tag == L"WSTabBar";
        if (GetWindow())
        {
            Invalidate();
        }
    };
    widget_->repaint = [this](NimRect r)
    {
        if (GetWindow() && IsVisible())
        {
            const double scale = widget_->scale;
            GetWindow()->Invalidate({int(std::floor(r.x * scale)), int(std::floor(r.y * scale)),
                                     int(std::ceil(r.Right() * scale)), int(std::ceil(r.Bottom() * scale))});
        }
    };
    widget_->arrange = [this]
    {
        arrange_ = true;
        if (GetWindow() && GetWindow()->GetRoot() && widget_->window)
        {
            GetWindow()->GetRoot()->Arrange();
        }
    };
    widget_->measure = widget_->arrange;
    widget_->copy = [this](const auto& s)
    {
        CopyText(s);
    };
}

WSHost::~WSHost()
{
    hostProperties_.Disconnect();
    WSAnimationTimer::Current().Remove(this);
    widget_->invalidate = {};
    widget_->repaint = {};
    if (WSWidget::Focused(widget_->window) == widget_)
    {
        WSWidget::ClearFocus(widget_->window);
    }
    widget_->SetEventParent({});
    widget_->measure = {};
    widget_->arrange = {};
    widget_->copy = {};
    widget_->window = 0;
}

bool WSHost::SharedAttribute(const std::wstring& name)
{
    static const std::set<std::wstring> keys = {L"name",      L"width",    L"height",    L"minwidth",
                                                L"minheight", L"maxwidth", L"maxheight", L"visible",
                                                L"enabled",   L"margin"};
    return keys.count(name) != 0;
}

void WSHost::ApplyAttribute(const std::wstring& name, const std::wstring& value)
{
    if (name == L"visible" || name == L"enabled")
    {
        bool flag = value.empty() || value == L"1" || value == L"true";
        ui::Box::SetAttribute(name, flag ? L"true" : L"false");
    }
    else
    {
        ui::Box::SetAttribute(name, value);
    }
}

void WSHost::SetAttribute(const std::wstring& name, const std::wstring& value)
{
    static const std::set<std::wstring> native = {L"class", L"tooltip", L"halign", L"valign",
                                                  L"float", L"padding", L"bkcolor"};
    if (!initialized_)
    {
        attributes_[name] = value;
    }
    if (native.count(name) || (!initialized_ && SharedAttribute(name)))
    {
        ApplyAttribute(name, value);
    }
    else if (initialized_)
    {
        widget_->Set(name, value);
    }
}

void WSHost::FinishAttributes()
{
    if (initialized_)
    {
        return;
    }
    initialized_ = true;
    widget_->Configure(std::move(attributes_));
    hostProperties_ = widget_->BindHostProperties(
        [this](const auto& name, const auto& value)
        {
            if (SharedAttribute(name))
            {
                ApplyAttribute(name, value);
            }
        });
}

void WSHost::SetPos(ui::UiRect r)
{
    ui::Control::SetPos(r);
    ArrangeSlots();
}

void WSHost::SetInternVisible(bool visible)
{
    ui::Control::SetInternVisible(visible);
    if (IsVisible())
    {
        arrange_ = true;
        return;
    }
    for (int i = 0; i < GetCount(); ++i)
    {
        GetItemAt(i)->SetInternVisible(false);
    }
}

void WSHost::ArrangeSlots()
{
    FinishAttributes();
    arrange_ = false;
    auto r = GetPos();
    double scale = WSDpiScope::Dpi(GetWindow() ? GetWindow()->GetHWND() : nullptr) / 96.;
    auto* ancestor = GetParent();
    while (ancestor && !dynamic_cast<WSHost*>(ancestor))
    {
        ancestor = ancestor->GetParent();
    }
    auto* parent = dynamic_cast<WSHost*>(ancestor);
    widget_->SetEventParent(parent ? parent->Widget() : nullptr);
    widget_->scale = scale;
    widget_->window = GetWindow() ? reinterpret_cast<uintptr_t>(GetWindow()->GetHWND()) : 0;
    if (widget_->window && widget_->AcceptsFiles())
    {
        DragAcceptFiles(GetWindow()->GetHWND(), TRUE);
    }
    auto logical = [scale](int v)
    {
        return int(std::round(v / scale));
    };
    auto pixel = [scale](int v)
    {
        return int(std::round(v * scale));
    };
    NimRect bounds{logical(r.left), logical(r.top), logical(r.right) - logical(r.left),
                   logical(r.bottom) - logical(r.top)};
    if (auto layout = std::dynamic_pointer_cast<WSCanvasEditor>(widget_))
    {
        std::vector<WSLayoutItem> items;
        items.reserve(GetCount());
        for (int i = 0; i < GetCount(); ++i)
        {
            auto* child = GetItemAt(i);
            WSLayoutItem item;
            if (auto* host = dynamic_cast<WSHost*>(child))
            {
                host->FinishAttributes();
                item = WSLayoutItem::From(*host->Widget(), bounds);
            }
            else
            {
                if (child->GetFixedWidth() > 0)
                {
                    item.preferred.w = logical(child->GetFixedWidth());
                }
                if (child->GetFixedHeight() > 0)
                {
                    item.preferred.h = logical(child->GetFixedHeight());
                }
            }
            items.push_back(std::move(item));
        }
        layout->SetLayoutItems(std::move(items));
    }
    widget_->Arrange(bounds, GetCount());
    for (int i = 0; i < GetCount(); ++i)
    {
        auto a = widget_->Slot(i);
        ui::UiRect target{0, 0, 0, 0};
        if (a.w > 0 && a.h > 0)
        {
            target = {pixel(a.x), pixel(a.y), pixel(a.Right()), pixel(a.Bottom())};
        }
        auto* child = GetItemAt(i);
        const bool show = IsVisible() && a.w > 0 && a.h > 0;
        // 已显示的容器不再逐层打开其余页签。重新显示时即使尺寸相同也要恢复子布局。
        const bool wasVisible = child->IsVisible();
        if (wasVisible != show)
        {
            child->SetInternVisible(show);
        }
        auto before = child->GetPos();
        const auto* host = dynamic_cast<WSHost*>(child);
        if (show && (!wasVisible || !::EqualRect(&target, &before) || (host && host->Widget()->scale != scale)))
        {
            child->SetPos(target);
        }
    }
}

void WSHost::Paint(ui::IRenderContext* dc, const ui::UiRect&)
{
    if (arrange_)
    {
        ArrangeSlots();
    }
    NimCanvas* canvas = nullptr;
#ifdef NIM_WITH_SKIA
    if (auto* context = dynamic_cast<WSWinSkiaContext*>(dc))
    {
        canvas = context->Begin(float(widget_->scale));
    }
#endif
    if (canvas)
    {
        widget_->Paint(*canvas, hover_, IsFocused(), IsEnabled());
    }
    else
    {
        WSCanvas p(dc->GetDC(), float(widget_->scale));
        widget_->Paint(p, hover_, IsFocused(), IsEnabled());
    }
    if (widget_->Animated())
    {
        WSAnimationTimer::Current().Watch(this);
    }
}

void WSHost::CopyText(const std::wstring& value)
{
    if (!OpenClipboard(GetWindow()->GetHWND()))
    {
        return;
    }
    const size_t bytes = (value.size() + 1) * sizeof(wchar_t);
    auto memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (auto* dest = GlobalLock(memory))
    {
        memcpy(dest, value.c_str(), bytes);
        GlobalUnlock(memory);
        EmptyClipboard();
        if (SetClipboardData(CF_UNICODETEXT, memory))
        {
            memory = nullptr;
        }
    }
    if (memory)
    {
        GlobalFree(memory);
    }
    CloseClipboard();
}

std::wstring WSHost::PasteText(HWND window)
{
    std::wstring s;
    if (OpenClipboard(window))
    {
        auto data = GetClipboardData(CF_UNICODETEXT);
        if (auto* ptr = GlobalLock(data))
        {
            s = static_cast<const wchar_t*>(ptr);
            GlobalUnlock(data);
        }
        CloseClipboard();
    }
    return s;
}

// 候选窗跟随实际光标，单元格、普通输入框和多行编辑器共享这条路径。
void WSHost::PositionInputMethod()
{
    if (!widget_->AcceptsText() || !GetWindow())
    {
        return;
    }
    const HWND hwnd = GetWindow()->GetHWND();
    const auto context = ::ImmGetContext(hwnd);
    if (!context)
    {
        return;
    }
    const WSScreen screen{{}, widget_->scale};
    auto box = screen.ToPixels(WSInputMethod::Caret(*widget_));
    auto scroll = GetScrollOffset();
    COMPOSITIONFORM composition{};
    composition.dwStyle = CFS_POINT;
    composition.ptCurrentPos = {box.x - scroll.x, box.y - scroll.y};
    ::ImmSetCompositionWindow(context, &composition);
    CANDIDATEFORM candidates{};
    candidates.dwStyle = CFS_CANDIDATEPOS;
    candidates.ptCurrentPos = {box.x - scroll.x, box.Bottom() - scroll.y};
    ::ImmSetCandidateWindow(context, &candidates);
    ::ImmReleaseContext(hwnd, context);
}

void WSHost::HandleMessage(ui::EventArgs& e)
{
    if (!IsVisible() || !IsEnabled())
    {
        return;
    }
    using T = WSInput::Type;
    using K = WSInput::Key;
    auto w = widget_;
    WSInput input{T::Key};
    auto pt = e.ptMouse;
    auto offset = GetScrollOffset();
    pt.x += offset.x;
    pt.y += offset.y;
    const WSScreen screen{{}, w->scale};
    input.x = screen.Logical(pt.x);
    input.y = screen.Logical(pt.y);
    input.ctrl = ::GetKeyState(VK_CONTROL) < 0;
    input.shift = ::GetKeyState(VK_SHIFT) < 0;
    switch (e.Type)
    {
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
    case ui::kEventSetFocus:
        w->SetFocused(true);
        return;
    case ui::kEventImeStartComposition:
        PositionInputMethod();
        return;
    case ui::kEventKillFocus:
        highSurrogate_ = 0;
        w->SetFocused(false);
        return;
    case ui::kEventChar:
        if (e.chKey < 32 || input.ctrl)
        {
            return;
        }
        if (e.chKey >= 0xd800 && e.chKey <= 0xdbff)
        {
            highSurrogate_ = wchar_t(e.chKey);
            return;
        }
        if (e.chKey >= 0xdc00 && e.chKey <= 0xdfff)
        {
            if (!highSurrogate_)
            {
                return;
            }
            input.text += highSurrogate_;
        }
        highSurrogate_ = 0;
        input.text += wchar_t(e.chKey);
        break;
    case ui::kEventKeyDown:
        switch (e.chKey)
        {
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
        case 'Z':
        case 'Y':
            if (input.ctrl)
            {
                input.key = e.chKey == 'Y' || input.shift ? K::Redo : K::Undo;
            }
            break;
        case 'X':
            if (input.ctrl)
            {
                input.key = K::Cut;
            }
            break;
        case 'C':
            if (input.ctrl)
            {
                input.key = K::Copy;
            }
            break;
        case 'A':
            if (input.ctrl)
            {
                input.key = K::SelectAll;
            }
            break;
        case 'V':
            if (input.ctrl)
            {
                input.key = K::Paste;
                input.text = PasteText(GetWindow()->GetHWND());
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
    {
        hover_ = true;
    }
    if (input.type == T::Leave)
    {
        hover_ = false;
    }
    if (w->tag == L"WSHotkeyEdit" && e.Type == ui::kEventKeyDown && input.ctrl && e.chKey >= 'A' &&
        e.chKey <= 'Z')
    {
        input.text.assign(1, wchar_t(e.chKey));
    }
    if (!w->Input(input) && w->window && (input.type == T::Wheel || input.type == T::Blur))
    {
        ui::Box::HandleMessage(e);
    }
}

// 顶层窗口先处理弹层，避免菜单外的点击传给下面的控件。
bool WSHost::RouteWindow(HWND hwnd, UINT message, WPARAM key, LPARAM data)
{
    const auto window = reinterpret_cast<uintptr_t>(hwnd);
    if (message == WM_DESTROY)
    {
        WSOverlay::Destroy(window);
        return false;
    }
    WSInput event{WSInput::Type::Key};
    event.ctrl = ::GetKeyState(VK_CONTROL) < 0;
    event.shift = ::GetKeyState(VK_SHIFT) < 0;
    const bool color = WSOverlay::EditingColor(window);
    if (color && message == WM_LBUTTONUP)
    {
        // 弹层只结束自己的拖动，原宿主仍需接收抬起消息以释放鼠标捕获。
        WSOverlay::Route(window, {WSInput::Type::Release});
        return false;
    }
    if (color && message == WM_CHAR)
    {
        if (key < 32 || event.ctrl)
        {
            return true;
        }
        event.text.assign(1, wchar_t(key));
    }
    else if (message == WM_KEYDOWN)
    {
        if (key == VK_F12 && WSInspector::Toggle(window))
        {
            ::InvalidateRect(hwnd, nullptr, FALSE);
            ::PostMessageW(hwnd, WM_PAINT, 0, 0);
            return true;
        }
        if (event.ctrl && key >= 'A' && key <= 'Z' && !WSOverlay::Active(window))
        {
            std::wstring chord = event.shift ? L"Ctrl+Shift+" : L"Ctrl+";
            if (WSShortcutManager::Invoke(chord + wchar_t(key), window))
            {
                return true;
            }
        }
        if (color)
        {
            if (event.ctrl && key == 'V')
            {
                event.key = WSInput::Key::Paste;
                event.text = PasteText(hwnd);
            }
            else if (event.ctrl && key == 'C')
            {
                event.key = WSInput::Key::Copy;
            }
            else if (event.ctrl && key == 'A')
            {
                event.key = WSInput::Key::SelectAll;
            }
            else if (key == VK_BACK || key == VK_DELETE)
            {
                event.key = key == VK_BACK ? WSInput::Key::Back : WSInput::Key::Delete;
            }
            else if (key == VK_LEFT || key == VK_RIGHT)
            {
                event.key = key == VK_LEFT ? WSInput::Key::Left : WSInput::Key::Right;
            }
        }
        switch (key)
        {
        case VK_ESCAPE:
            event.key = WSInput::Key::Escape;
            break;
        case VK_UP:
            event.key = WSInput::Key::Up;
            break;
        case VK_DOWN:
            event.key = WSInput::Key::Down;
            break;
        case VK_RETURN:
            event.key = WSInput::Key::Enter;
            break;
        default:
            break;
        }
    }
    else
    {
        if (!WSOverlay::Active(window) && !WSInspector::Enabled(window))
        {
            return false;
        }
        POINT pt{GET_X_LPARAM(data), GET_Y_LPARAM(data)};
        switch (message)
        {
        case WM_MOUSEMOVE:
            event.type = WSInput::Type::Move;
            break;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN:
            event.type = WSInput::Type::Press;
            break;
        case WM_MOUSEWHEEL:
            event.type = WSInput::Type::Wheel;
            event.delta = GET_WHEEL_DELTA_WPARAM(key) > 0 ? -1 : 1;
            ::ScreenToClient(hwnd, &pt);
            break;
        default:
            return false;
        }
        const WSScreen screen{{}, WSDpiScope::Dpi(hwnd) / 96.};
        event.x = screen.Logical(pt.x);
        event.y = screen.Logical(pt.y);
    }
    if (WSOverlay::Route(window, event) || WSInspector::Route(window, event))
    {
        ::InvalidateRect(hwnd, nullptr, FALSE);
        ::PostMessageW(hwnd, WM_PAINT, 0, 0);
        return true;
    }
    return false;
}

void WSHost::DrawOverlays(HWND hwnd, ui::IRenderContext* context, const ui::UiRect& bounds)
{
    auto id = reinterpret_cast<uintptr_t>(hwnd);
    if (!WSInspector::Enabled(id) && !WSOverlay::Active(id))
    {
        return;
    }
    float scale = WSDpiScope::Dpi(hwnd) / 96.f;
    NimRect client{0, 0, int(bounds.GetWidth() / scale), int(bounds.GetHeight() / scale)};
    auto draw = [&](NimCanvas& p)
    {
        WSOverlay::Paint(id, p, client);
        WSInspector::End(id, p, client);
    };
#ifdef NIM_WITH_SKIA
    if (auto* skia = dynamic_cast<WSWinSkiaContext*>(context))
    {
        if (auto* canvas = skia->Begin(scale))
        {
            draw(*canvas);
            return;
        }
    }
#endif
    WSCanvas canvas(context->GetDC(), scale);
    draw(canvas);
}
