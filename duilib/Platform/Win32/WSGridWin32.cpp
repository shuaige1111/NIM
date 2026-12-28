#include "duilib/UIlib.h"
#include <algorithm>

COLORREF WSGrid::Ink(Tone tone)
{
    switch (tone)
    {
    case Tone::Muted:
        return RGB(156, 180, 204);
    case Tone::Key:
        return RGB(139, 201, 255);
    case Tone::Gain:
        return RGB(255, 132, 138);
    case Tone::Loss:
        return RGB(77, 216, 167);
    case Tone::Danger:
        return RGB(255, 114, 124);
    case Tone::Good:
        return RGB(106, 230, 208);
    case Tone::Warning:
        return RGB(255, 195, 110);
    default:
        return RGB(220, 232, 246);
    }
}

// 只画可见行。以整行高度居中文字，分隔线单独占一像素。
void WSGrid::Paint(ui::IRenderContext* render, const ui::UiRect& clip)
{
    auto bounds = GetPos();
    RECT intersection{};
    if (!IntersectRect(&intersection, &bounds, &clip))
    {
        return;
    }
    HDC dc = render->GetDC();
    const bool skia = WSRenderer::Current() == WSRenderer::Backend::Skia;
    auto argb = [](COLORREF color) -> DWORD
    {
        return 0xff000000u | (GetRValue(color) << 16) | (GetGValue(color) << 8) | GetBValue(color);
    };
    int saved = SaveDC(dc);
    IntersectClipRect(dc, intersection.left, intersection.top, intersection.right, intersection.bottom);
    SetBkMode(dc, TRANSPARENT);
    const int l = bounds.left, t = bounds.top;
    auto fill = [&](int x, int y, int w, int h, COLORREF color)
    {
        RECT rect{l + x, t + y, l + x + w, t + y + h};
        if (skia)
        {
            render->DrawColor({rect.left, rect.top, rect.right, rect.bottom}, argb(color));
            return;
        }
        SetDCBrushColor(dc, color);
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    };
    fill(0, 0, GetWidth(), GetHeight(), RGB(16, 29, 45));
    const int pad = NimUi::Scale(7);
    auto draw = [&](int row, int yy, const TableRow* data)
    {
        bool header = !data;
        int h = header ? head_ : line_;
        COLORREF bg = header            ? RGB(29, 49, 70)
                      : row == current_ ? RGB(29, 76, 84)
                      : row == hover_   ? RGB(31, 56, 77)
                      : row % 2         ? RGB(21, 36, 54)
                                        : RGB(18, 32, 49);
        fill(0, yy, width_, h - 1, bg);
        fill(0, yy + h - 1, width_, 1, RGB(38, 58, 78));
        if (!header && row == current_)
        {
            fill(0, yy, 3, h, RGB(90, 216, 199));
        }
        for (int k = 0; k < int(table_.columns.size()); ++k)
        {
            int left = edges_[k] - x_, right = edges_[k + 1] - x_;
            if (left >= width_)
            {
                break;
            }
            if (right <= 0)
            {
                continue;
            }
            const auto& col = table_.columns[k];
            const bool sorted = header && k == state_.sortColumn;
            if (header)
            {
                fill(right - 1, yy + pad, 1, h - 2 * pad, RGB(53, 76, 98));
            }
            RECT cell{l + left + pad, t + yy + 1, l + right - pad, t + yy + h - 1};
            auto label = header ? col.title : data->cells[k].text;
            if (sorted)
            {
                label += state_.descending ? L" ↓" : L" ↑";
            }
            const auto color =
                header ? (sorted ? RGB(98, 233, 213) : RGB(187, 210, 232)) : Ink(data->cells[k].tone);
            const auto flags = DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS |
                               (col.right && !header ? DT_RIGHT : DT_LEFT);
            if (skia)
            {
                render->DrawText({cell.left, cell.top, cell.right, cell.bottom}, label, argb(color),
                                 header ? L"small" : L"body", flags);
            }
            else
            {
                SetTextColor(dc, color);
                DrawTextW(dc, label.c_str(), int(label.size()), &cell, flags);
            }
        }
    };
    int body = SaveDC(dc);
    IntersectClipRect(dc, l, t + head_, l + width_, t + head_ + height_);
    SelectObject(dc, ui::GlobalManager::GetFont(L"body"));
    for (int i = y_ / line_; i < int(table_.rows.size()) && (i + 1) * line_ - y_ <= height_; ++i)
    {
        draw(i, head_ + i * line_ - y_, &table_.rows[i]);
    }
    if (table_.rows.empty())
    {
        RECT empty{l, t + head_, l + width_, t + head_ + height_};
        if (skia)
        {
            render->DrawText({empty.left, empty.top, empty.right, empty.bottom}, L"暂无数据",
                             argb(Ink(Tone::Muted)), L"body", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        else
        {
            SetTextColor(dc, Ink(Tone::Muted));
            DrawTextW(dc, L"暂无数据", -1, &empty, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
    RestoreDC(dc, body);
    SelectObject(dc, ui::GlobalManager::GetFont(L"small"));
    draw(-1, 0, nullptr);
    if (maxY_)
    {
        fill(width_, 0, bar_, head_ + height_, RGB(14, 26, 41));
    }
    for (bool horizontal : {false, true})
    {
        auto thumb = Thumb(horizontal);
        if (thumb.GetWidth() > 0 && thumb.GetHeight() > 0)
        {
            fill(thumb.left + 1, thumb.top + 1, thumb.GetWidth() - 2, thumb.GetHeight() - 2, RGB(67, 100, 125));
        }
    }
    RestoreDC(dc, saved);
}

void WSGrid::FitColumn(int index)
{
    auto window = GetWindow()->GetHWND();
    auto dc = ::GetDC(window);
    if (!dc)
    {
        return;
    }
    auto before = ::SelectObject(dc, ui::GlobalManager::GetFont(L"body"));
    auto render =
        WSRenderer::Current() == WSRenderer::Backend::Skia ? ui::GlobalManager::CreateRenderContext() : nullptr;
    auto measure = [dc, &render](const std::wstring& text)
    {
        if (render)
        {
            return int(render->MeasureText(text, L"body", DT_SINGLELINE).GetWidth());
        }
        SIZE size{};
        ::GetTextExtentPoint32W(dc, text.data(), int(text.size()), &size);
        return int(size.cx);
    };
    int width = measure(table_.columns[index].title) + NimUi::Scale(16);
    for (const auto& row : table_.rows)
    {
        width = (std::max)(width, measure(row.cells[index].text));
    }
    ::SelectObject(dc, before);
    ::ReleaseDC(window, dc);
    ResizeColumn(index, width + NimUi::Scale(18));
}

void WSGrid::HandleMessage(ui::EventArgs& e)
{
    if (e.Type == ui::kEventMouseScrollWheel)
    {
        const int delta = int(e.wParam) > 0 ? -1 : 1;
        if ((::GetKeyState(VK_SHIFT) < 0 || !maxY_) && maxX_)
        {
            return Move(x_ + delta * line_ * 3, y_);
        }
        if (maxY_)
        {
            return Move(x_, y_ + delta * line_ * 3);
        }
        return ui::Control::HandleMessage(e);
    }
    if (e.Type == ui::kEventKeyDown)
    {
        if (e.chKey == 'C' && ::GetKeyState(VK_CONTROL) < 0)
        {
            return Copy();
        }
        if (e.chKey == VK_RETURN && Current() && pick)
        {
            return pick(*Current(), column_, true);
        }
        if (e.chKey == VK_LEFT || e.chKey == VK_RIGHT)
        {
            return Move(x_ + (e.chKey == VK_LEFT ? -1 : 1) * line_ * 2, y_);
        }
        int last = int(table_.rows.size()) - 1;
        if (last < 0)
        {
            return;
        }
        int delta = (std::max)(1, height_ / line_);
        switch (e.chKey)
        {
        case VK_UP:
            --current_;
            break;
        case VK_DOWN:
            ++current_;
            break;
        case VK_PRIOR:
            current_ -= delta;
            break;
        case VK_NEXT:
            current_ += delta;
            break;
        case VK_HOME:
            current_ = 0;
            break;
        case VK_END:
            current_ = last;
            break;
        default:
            return ui::Control::HandleMessage(e);
        }
        current_ = std::clamp(current_, 0, last);
        Move(x_, (std::max)((current_ + 1 - delta) * line_, (std::min)(y_, current_ * line_)));
        if (pick)
        {
            pick(*Current(), -1, false);
        }
        return;
    }
    const auto bounds = GetPosWithScrollOffset();
    const int px = e.ptMouse.x - bounds.left, py = e.ptMouse.y - bounds.top;
    int row = py < head_ ? -1 : (py - head_ + y_) / line_;
    if (e.Type == ui::kEventMouseLeave)
    {
        hover_ = -1;
        Invalidate();
    }
    const int boundary = py >= 0 && py < head_ && px < width_ ? BorderAt(px) : -1;
    if (e.Type == ui::kEventSetCursor && (boundary >= 0 || resizing_ >= 0))
    {
        ::SetCursor(::LoadCursorW(nullptr, IDC_SIZEWE));
        return;
    }
    if (e.Type == ui::kEventMouseMove && resizing_ >= 0)
    {
        ResizeColumn(resizing_, previous_ + px - start_);
        return;
    }
    if (e.Type == ui::kEventMouseMove && drag_)
    {
        bool horiz = drag_ == 1;
        auto thumb = Thumb(horiz);
        int track = horiz ? width_ - thumb.GetWidth() : height_ - thumb.GetHeight();
        if (track > 0)
        {
            int value = previous_ + Ratio((horiz ? px : py) - start_, horiz ? maxX_ : maxY_, track);
            Move(horiz ? value : x_, horiz ? y_ : value);
        }
        return;
    }
    if (e.Type == ui::kEventMouseMove && row != hover_)
    {
        hover_ = row;
        Invalidate();
    }
    if (e.Type == ui::kEventMouseButtonUp)
    {
        drag_ = 0;
        resizing_ = -1;
        return;
    }
    bool right = e.Type == ui::kEventMouseRightButtonUp;
    bool twice = e.Type == ui::kEventInternalDoubleClick;
    if (!right && !twice && e.Type != ui::kEventMouseButtonDown)
    {
        return ui::Control::HandleMessage(e);
    }
    SetFocus();
    if (boundary >= 0 && !right)
    {
        if (twice)
        {
            return FitColumn(boundary);
        }
        resizing_ = boundary;
        start_ = px;
        previous_ = edges_[boundary + 1] - edges_[boundary];
        return;
    }
    if (py >= head_ + height_ || px >= width_)
    {
        bool horiz = py >= head_ + height_;
        auto thumb = Thumb(horiz);
        if (right || twice || !(horiz ? maxX_ : maxY_))
        {
            return;
        }
        start_ = horiz ? px : py;
        previous_ = horiz ? x_ : y_;
        if (px >= thumb.left && px < thumb.right && py >= thumb.top && py < thumb.bottom)
        {
            drag_ = horiz ? 1 : 2;
        }
        else if (horiz)
        {
            Move(x_ + (px < thumb.left ? -width_ : width_), y_);
        }
        else
        {
            Move(x_, y_ + (py < thumb.top ? -height_ : height_));
        }
        return;
    }
    int col = int(std::upper_bound(edges_.begin(), edges_.end(), px + x_) - edges_.begin()) - 1;
    if (col < 0 || col >= int(table_.columns.size()))
    {
        return;
    }
    if (row < 0)
    {
        if (!twice && !right && sortBy)
        {
            sortBy(col);
        }
        return;
    }
    if (row >= int(table_.rows.size()) || (row + 1) * line_ - y_ > height_)
    {
        return;
    }
    column_ = col;
    current_ = row;
    Invalidate();
    if (right)
    {
        if (context)
        {
            context(*Current());
        }
        else
        {
            Copy();
        }
    }
    else if (pick)
    {
        pick(*Current(), col, twice);
    }
}
