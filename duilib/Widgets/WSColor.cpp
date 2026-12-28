#include "WSColor.h"

#include <iomanip>
#include <sstream>

bool WSColor::Valid(const std::wstring& value, bool list)
{
    if (value.empty() || (list && value.back() == L'|'))
    {
        return false;
    }
    if (list)
    {
        auto colors = Split(value);
        return std::all_of(colors.begin(), colors.end(),
                           [](const auto& color)
                           {
                               return Valid(color);
                           });
    }
    auto offset = value[0] == L'#' ? 1u : 0u;
    return (value.size() - offset == 6 || value.size() - offset == 8) &&
           value.find_first_not_of(L"0123456789abcdefABCDEF", offset) == std::wstring::npos;
}

std::wstring WSColor::Hex(uint32_t value)
{
    std::wostringstream s;
    s << L"#" << std::hex << std::uppercase << std::setw(8) << std::setfill(L'0') << value;
    return s.str();
}

uint32_t WSColor::ParseHex(const std::wstring& value, uint32_t fallback)
{
    return Color(value, fallback);
}

void WSColor::FormatColor()
{
    hex_ = Hex(value_);
}

void WSColor::Load()
{
    stops_.clear();
    for (auto& s : Split(Get(L"colors", L"#376ce1|#07b6ac|#c8dd69|#ffc857|#df553c")))
    {
        stops_.push_back(Color(s, theme.accent));
    }
    if (stops_.empty())
    {
        stops_.push_back(theme.accent);
    }
    position_ = std::clamp(Number(L"position", .5), 0., 1.);
    value_ = Color(Get(L"value"), Sample(position_));
    FormatColor();
}

uint32_t WSColor::Sample(double t) const
{
    if (stops_.empty() || !std::isfinite(t))
    {
        return theme.accent;
    }
    double index = std::clamp(t, 0., 1.) * (stops_.size() - 1);
    size_t i = size_t(index);
    return Mix(stops_[i], stops_[std::min(i + 1, stops_.size() - 1)], index - i);
}

void WSColor::Draw(NimCanvas& p)
{
    auto r = bounds_.Inset(6, 4);
    bool picker = tag == L"WSColorPicker";
    int h = std::max(3, r.h - (picker ? theme.row + 15 : 0));
    for (int i = 0; i < r.w; ++i)
    {
        double f = double(i) / std::max(1, r.w - 1);
        p.Fill({r.x + i, r.y, 1, h}, Sample(f));
        if (picker)
        {
            p.Fill({r.x + i, r.y + h + 5, 1, 8}, Mix(theme.panel, value_ | 0xff000000, f));
        }
    }
    int x = r.x + int(position_ * (r.w - 1));
    p.Fill({x - 2, r.y, 5, h}, theme.surface);
    p.Fill({x - 1, r.y, 3, h}, theme.ink);
    if (picker)
    {
        Dot(p, r.x + int((value_ >> 24) / 255. * r.w), r.y + h + 9, 5, theme.ink);
        NimRect a{r.x, r.Bottom() - theme.row, r.w, theme.row};
        p.Fill({a.x, a.y + 4, 22, a.h - 8}, value_);
        Label(p, {a.x + 28, a.y, a.w - 28, a.h}, hex_ + (editing_ ? L"│" : L""));
    }
}

bool WSColor::Handle(const WSInput& e)
{
    if (e.type == WSType::Key && editing_)
    {
        if (e.key == WSKey::Enter || e.key == WSKey::Escape)
        {
            if (e.key == WSKey::Enter)
            {
                value_ = Color(hex_, value_);
            }
            editing_ = false;
            FormatColor();
            Emit(L"commit", -1, hex_);
        }
        else if (e.key == WSKey::Back && !hex_.empty())
        {
            hex_.pop_back();
        }
        else if (e.text.find_first_not_of(L"#0123456789abcdefABCDEF") == std::wstring::npos &&
                 hex_.size() + e.text.size() <= 9)
        {
            hex_ += e.text;
        }
        return true;
    }
    if (e.type == WSType::Release || e.type == WSType::Cancel)
    {
        if (drag_ && e.type == WSType::Release)
        {
            Emit(L"commit", -1, hex_, -1, position_);
        }
        drag_ = 0;
        return true;
    }
    if (e.type == WSType::Blur)
    {
        editing_ = false;
        FormatColor();
        drag_ = 0;
        return false;
    }
    auto r = bounds_.Inset(6, 4);
    if (e.Click())
    {
        bool picker = tag == L"WSColorPicker";
        if (picker && e.y >= r.Bottom() - theme.row)
        {
            hex_.clear();
            editing_ = true;
            return true;
        }
        editing_ = false;
        drag_ = (picker && e.y >= r.Bottom() - theme.row - 15) ? 2 : 1;
    }
    if (!drag_)
    {
        return false;
    }
    double f = std::clamp(double(e.x - r.x) / std::max(1, r.w - 1), 0., 1.);
    if (drag_ == 2)
    {
        value_ = (value_ & 0xffffff) | (uint32_t(255 * f) << 24);
    }
    else
    {
        position_ = f;
        value_ = (value_ & 0xff000000) | (Sample(f) & 0xffffff);
    }
    FormatColor();
    Emit(L"preview", -1, hex_, -1, position_);
    return true;
}
