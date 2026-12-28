#include "WSColorPanel.h"
#include "WSPaint.h"
#include <sstream>

WSColorPanel::WSColorPanel(const std::wstring& value, bool list, int index,
                           const std::vector<std::wstring>& choices, uint32_t fallback)
    : list_(list)
{
    std::wistringstream input(value);
    for (std::wstring part; std::getline(input, part, L'|');)
    {
        if (WSColor::Valid(part))
        {
            values_.push_back(part);
        }
    }
    if (values_.empty())
    {
        values_.push_back(WSColor::Hex(fallback));
    }
    selected_ = std::clamp(index, 0, int(values_.size()) - 1);
    for (const auto& choice : choices)
    {
        if (WSColor::Valid(choice) && palette_.size() < 16)
        {
            palette_.push_back(WSColor::ParseHex(choice, fallback));
        }
    }
    for (uint32_t color : {0xff425ed3u, 0xff1781d8u, 0xff0a9489u, 0xff2d964du, 0xffd98c0cu, 0xffdb4848u,
                           0xffcb458cu, 0xff8954cfu, 0xff182137u, 0xff3a485fu, 0xff74859eu, 0xffaebacdu,
                           0xffdae3edu, 0xfff2f5fau, 0xffffffffu, 0xff000000u})
    {
        if (palette_.size() < 16 && std::find(palette_.begin(), palette_.end(), color) == palette_.end())
        {
            palette_.push_back(color);
        }
    }
    Pick(WSColor::ParseHex(values_[selected_], fallback), true);
}

uint32_t WSColorPanel::Hue(double position)
{
    static const uint32_t colors[] = {0xffff0000, 0xffffff00, 0xff00ff00, 0xff00ffff,
                                      0xff0000ff, 0xffff00ff, 0xffff0000};
    const double v = std::clamp(position, 0., 1.) * 6;
    const int i = std::min(5, int(v));
    return WSPainter::Blend(colors[i], colors[i + 1], v - i);
}

void WSColorPanel::ShowValue()
{
    values_[selected_] = WSColor::Hex(current_);
    edit_->Configure({{L"text", values_[selected_]}, {L"maxlength", L"32"}});
    typing_ = false;
}

void WSColorPanel::Pick(uint32_t color, bool updateText)
{
    current_ = color;
    const double r = (color >> 16) & 255, g = (color >> 8) & 255, b = color & 255;
    double high = std::max({r, g, b}), low = std::min({r, g, b}), span = high - low;
    brightness_ = high / 255;
    saturation_ = high > 0 ? span / high : 0;
    if (span > 0)
    {
        const double sector = high == r ? (g - b) / span : high == g ? (b - r) / span + 2 : (r - g) / span + 4;
        hue_ = (sector < 0 ? sector + 6 : sector) / 6;
    }
    if (updateText)
    {
        ShowValue();
    }
    else
    {
        values_[selected_] = edit_->text;
    }
}

std::wstring WSColorPanel::Value() const
{
    std::wstring result;
    for (const auto& value : values_)
    {
        if (!result.empty())
        {
            result += L'|';
        }
        result += value;
    }
    return result;
}

bool WSColorPanel::ValidText() const
{
    return WSColor::Valid(edit_->text);
}

// 从选色区域的相对位置计算饱和度和明度，改变色相时保留透明度。
void WSColorPanel::Adjust(int x, int y)
{
    auto fraction = [](int value, int extent)
    {
        return std::clamp(double(value) / std::max(1, extent - 1), 0., 1.);
    };
    if (drag_ == 1)
    {
        saturation_ = fraction(x - plane_.x, plane_.w);
        brightness_ = 1 - fraction(y - plane_.y, plane_.h);
    }
    else if (drag_ == 2)
    {
        hue_ = fraction(x - hueBar_.x, hueBar_.w);
    }
    else if (drag_ == 3)
    {
        auto alpha = uint32_t(std::round(255 * fraction(x - alphaBar_.x, alphaBar_.w)));
        current_ = (current_ & 0xffffffu) | (alpha << 24);
        ShowValue();
        return;
    }
    auto color = WSPainter::Blend(0xffffffff, Hue(hue_), saturation_);
    auto rgb = WSPainter::Blend(0xff000000, color, brightness_);
    current_ = (current_ & 0xff000000u) | (rgb & 0xffffffu);
    ShowValue();
}

void WSColorPanel::DrawSpectrum(NimCanvas& p)
{
    WSPainter::Gradient(p, plane_, 0xffffffff, Hue(hue_));
    WSPainter::Gradient(p, plane_, 0x00000000, 0xff000000, true);
    auto x = plane_.x + int(saturation_ * (plane_.w - 1));
    auto y = plane_.y + int((1 - brightness_) * (plane_.h - 1));
    p.Stroke({x - 4, y - 4, 9, 9}, 0xff222222);
    p.Stroke({x - 3, y - 3, 7, 7}, 0xffffffff);
    for (int i = 0; i < hueBar_.w; ++i)
    {
        auto f = double(i) / std::max(1, hueBar_.w - 1);
        p.Fill({hueBar_.x + i, hueBar_.y, 1, hueBar_.h}, Hue(f));
        auto rgb = current_ | 0xff000000u;
        auto base = (i / 6) % 2 ? 0xffd7dce1u : 0xffffffffu;
        p.Fill({alphaBar_.x + i, alphaBar_.y, 1, 6}, WSPainter::Blend(base, rgb, f));
        p.Fill({alphaBar_.x + i, alphaBar_.y + 6, 1, 6},
               WSPainter::Blend(base == 0xffffffffu ? 0xffd7dce1u : 0xffffffffu, rgb, f));
    }
    auto cursor = [&p](NimRect bar, double fraction)
    {
        int x = bar.x + int((bar.w - 1) * fraction);
        p.Fill({x - 2, bar.y - 2, 5, bar.h + 4}, 0xff202537);
        p.Fill({x - 1, bar.y - 1, 3, bar.h + 2}, 0xffffffff);
    };
    cursor(hueBar_, hue_);
    cursor(alphaBar_, (current_ >> 24) / 255.);
}

NimRect WSColorPanel::Draw(NimCanvas& p, const WSTheme& t, NimRect client, NimRect anchor)
{
    int width = std::min(288, client.w - 16);
    int height = std::min(list_ ? 368 : 334, client.h - 16);
    int left = std::clamp(anchor.Right() - width, client.x + 8, client.Right() - width - 8);
    int top = anchor.Bottom() + 5;
    if (top + height > client.Bottom() - 8)
    {
        top = anchor.y - height - 5;
    }
    top = std::clamp(top, client.y + 8, client.Bottom() - height - 8);
    area_ = {left, top, width, height};
    WSPainter::Shadow(p, area_, 8, 8, 0x42040818);
    WSPainter::RoundRect(p, area_, 8, t.line);
    WSPainter::RoundRect(p, area_.Inset(1, 1), 7, t.surface);
    if (width < 195 || height < 224)
    {
        p.Text(area_, L"请放大窗口", t.muted, 12, 1);
        return area_;
    }
    const int x = left + 12, w = width - 24;
    int y = top + 10;
    const auto button = [&](NimRect area, const std::wstring& text, bool primary)
    {
        WSPainter::RoundRect(p, area, 4, primary ? t.accent : t.panel);
        p.Text(area, text, primary ? 0xffffffff : t.ink, 13, 1, primary);
    };
    if (list_)
    {
        previous_ = {x, y, 28, 26};
        next_ = {x + w / 2, y, 28, 26};
        add_ = {x + w - 60, y, 28, 26};
        remove_ = {x + w - 28, y, 28, 26};
        button(previous_, L"‹", false);
        button(next_, L"›", false);
        button(add_, L"+", false);
        button(remove_, L"−", false);
        p.Text({x + 28, y, w / 2 - 28, 26},
               std::to_wstring(selected_ + 1) + L" / " + std::to_wstring(values_.size()), t.ink, 13, 1);
        y += 34;
    }
    plane_ = {x, y, w, std::max(12, area_.Bottom() - y - 201)};
    hueBar_ = {x, plane_.Bottom() + 10, w, 12};
    alphaBar_ = {x, hueBar_.Bottom() + 10, w, 12};
    DrawSpectrum(p);
    y = alphaBar_.Bottom() + 8;
    chips_.clear();
    for (int i = 0; i < int(palette_.size()); ++i)
    {
        int column = i % 8;
        NimRect chip{x + column * w / 8 + 2, y + i / 8 * 25, w / 8 - 5, 21};
        chips_.push_back(chip);
        WSPainter::RoundRect(p, chip, 4, palette_[i]);
        p.Stroke(chip, t.line);
        if (palette_[i] == current_)
        {
            p.Stroke(chip.Inset(-2, -2), t.accent);
        }
    }
    y += 54;
    p.Fill({x, y, 32, 32}, t.panel);
    p.Fill({x, y, 16, 16}, t.line);
    p.Fill({x + 16, y + 16, 16, 16}, t.line);
    p.Fill({x, y, 32, 32}, current_);
    p.Stroke({x, y, 32, 32}, t.line);
    edit_->theme = t;
    edit_->Arrange({x + 42, y, w - 42, 32}, 0);
    edit_->Paint(p, false, typing_, true);
    if (!ValidText())
    {
        p.Stroke(edit_->Bounds(), t.error);
    }
    cancel_ = {x, area_.Bottom() - 40, w / 2 - 4, 30};
    ok_ = {cancel_.Right() + 8, cancel_.y, w / 2 - 4, 30};
    button(cancel_, L"取消", false);
    button(ok_, ValidText() ? L"确定" : L"色值无效", ValidText());
    return area_;
}

WSColorPanel::Action WSColorPanel::Input(const WSInput& e)
{
    using Type = WSInput::Type;
    using Key = WSInput::Key;
    if (e.type == Type::Cancel || e.key == Key::Escape)
    {
        return Action::Cancel;
    }
    if (e.key == Key::Enter)
    {
        return ValidText() ? Action::Apply : Action::Redraw;
    }
    if (e.type == Type::Release)
    {
        drag_ = 0;
        return Action::None;
    }
    if (e.type == Type::Move && drag_)
    {
        Adjust(e.x, e.y);
        return Action::Redraw;
    }
    if (e.type == Type::Key)
    {
        if (!typing_ && (!e.text.empty() || e.key == Key::SelectAll || e.key == Key::Paste))
        {
            typing_ = true;
            edit_->Input({Type::Key, 0, 0, 0, Key::SelectAll});
        }
        if (typing_ || e.key == Key::Copy)
        {
            edit_->Input(e);
            if (ValidText())
            {
                Pick(WSColor::ParseHex(edit_->text, current_), false);
            }
            return Action::Redraw;
        }
    }
    if (!e.Click())
    {
        return Action::None;
    }
    auto hit = [&](NimRect r)
    {
        return r.Has(e.x, e.y);
    };
    if (!hit(area_) || hit(cancel_))
    {
        return Action::Cancel;
    }
    if (hit(ok_))
    {
        return ValidText() ? Action::Apply : Action::Redraw;
    }
    if (hit(edit_->Bounds()))
    {
        edit_->Input(e);
        if (!typing_ && !edit_->text.empty())
        {
            edit_->Input({Type::Key, 0, 0, 0, Key::SelectAll});
        }
        typing_ = true;
        return Action::Redraw;
    }
    if (list_ && (hit(previous_) || hit(next_) || hit(add_) || hit(remove_)))
    {
        if (hit(add_) && values_.size() < 256)
        {
            values_.insert(values_.begin() + selected_ + 1, WSColor::Hex(current_));
            ++selected_;
        }
        else if (hit(remove_) && values_.size() > 1)
        {
            values_.erase(values_.begin() + selected_);
            selected_ = std::min(selected_, int(values_.size()) - 1);
        }
        else if (hit(previous_) || hit(next_))
        {
            const int count = int(values_.size());
            selected_ = (selected_ + count + (hit(next_) ? 1 : -1)) % count;
        }
        Pick(WSColor::ParseHex(values_[selected_], current_), true);
        return Action::Redraw;
    }
    for (size_t i = 0; i < chips_.size(); ++i)
    {
        if (hit(chips_[i]))
        {
            Pick(palette_[i], true);
            return Action::Redraw;
        }
    }
    drag_ = hit(plane_) ? 1 : hit(hueBar_) ? 2 : hit(alphaBar_) ? 3 : 0;
    if (drag_)
    {
        Adjust(e.x, e.y);
    }
    return Action::Redraw;
}
