#include "WSNumeric.h"
#include <iomanip>
#include <limits>
#include <sstream>

void WSNumeric::Load()
{
    min_ = Number(L"min", Relative() ? -1 : 0);
    max_ = Number(L"max", Relative() ? 1 : 100);
    if (max_ < min_)
    {
        std::swap(max_, min_);
    }
    if (!std::isfinite(max_ - min_))
    {
        min_ = 0;
        max_ = 100;
    }
    step_ = std::max(1e-10, Number(L"step", Relative() ? .01 : 1));
    gap_ = std::clamp(Number(L"mingap"), 0., max_ - min_);
    int digits = 0;
    for (double v = step_; digits < 10 && std::abs(v - std::round(v)) > 1e-8; v *= 10)
    {
        ++digits;
    }
    precision_ = std::clamp(Integer(L"precision", digits), 0, 10);
    dragging_ = edit_ = -1;
    playing_ = false;
    const double initial = Number(L"value", Relative() ? 0 : min_);
    SetRange(Range() ? Number(L"lower", initial) : initial, Number(L"upper", max_));
    resetLow_ = low_;
    resetHigh_ = high_;
}

double WSNumeric::Snap(double v) const
{
    if (!std::isfinite(v) || v <= min_)
    {
        return min_;
    }
    if (v >= max_)
    {
        return max_;
    }
    return std::clamp(min_ + std::round((v - min_) / step_) * step_, min_, max_);
}

void WSNumeric::SetRange(double a, double b)
{
    high_ = Range() ? std::max(min_ + gap_, Snap(b)) : max_;
    low_ = std::min(Snap(a), Range() ? high_ - gap_ : max_);
    StoreValues();
    Refresh();
}

void WSNumeric::Commit(int part, double value)
{
    if (part == 1 && Range())
    {
        high_ = std::max(low_ + gap_, Snap(value));
    }
    else
    {
        low_ = std::min(Snap(value), Range() ? high_ - gap_ : max_);
    }
    StoreValues();
}

// 当前值和双击复位值分别保存。回调读取的是当前值，显示精度不会截断实际数值。
void WSNumeric::StoreValues()
{
    auto store = [this](const wchar_t* key, double number)
    {
        auto& current = props_[key];
        if (Parse(current, std::numeric_limits<double>::quiet_NaN()) == number)
        {
            return;
        }
        std::wostringstream out;
        out.imbue(std::locale::classic());
        out << std::setprecision(std::numeric_limits<double>::max_digits10) << number;
        current = out.str();
    };
    if (Range())
    {
        store(L"lower", low_);
        store(L"upper", high_);
    }
    else
    {
        store(L"value", low_);
    }
}

void WSNumeric::Notify(const std::wstring& action)
{
    Emit(action, part_, Format(part_ == 1 ? high_ : low_, precision_), -1, low_, high_);
}

int WSNumeric::FieldWidth() const
{
    if (!Flag(L"showvalue", true))
    {
        return 0;
    }
    return std::min(76, std::max(0, (bounds_.w - (Time() ? 110 : 38)) / (Range() ? 4 : 3)));
}

NimRect WSNumeric::Track() const
{
    const int left = bounds_.x + 10 + (Time() ? 3 * theme.row : 0);
    return {left, bounds_.y + bounds_.h / 2 - 2,
            std::max(1, bounds_.Right() - left - 12 - FieldWidth() * (Range() ? 2 : 1)), 4};
}

int WSNumeric::Position(double value) const
{
    const auto r = Track();
    return r.x + (max_ == min_ ? 0 : int(std::round((value - min_) / (max_ - min_) * r.w)));
}

void WSNumeric::Draw(NimCanvas& p)
{
    auto r = bounds_;
    if (Time())
    {
        for (int i = 0; i < 3; ++i)
        {
            Button(p, {r.x + i * theme.row, r.y, theme.row, r.h},
                   i == 0     ? L"◀"
                   : i == 2   ? L"▶"
                   : playing_ ? L"Ⅱ"
                              : L"▷",
                   i == 1 && playing_);
        }
    }
    auto t = Track();
    int y = t.y + 2, x = Position(low_),
        end = Range() ? Position(high_) : Position(Relative() ? std::clamp(0., min_, max_) : min_);
    p.Fill(t, theme.line);
    p.Fill({std::min(x, end), t.y, std::abs(x - end), t.h}, theme.accent);
    int ticks = std::clamp(Integer(L"ticks"), 0, 100);
    if (ticks)
    {
        for (int i = 0; i <= ticks; ++i)
        {
            p.Fill({t.x + t.w * i / ticks, y + 9, 1, 3}, theme.muted);
        }
    }
    for (auto& mark : items)
    {
        p.Fill({Position(Snap(Parse(mark, min_))), y - 8, 2, 16}, theme.warning);
    }
    auto thumb = [&](int px, int part)
    {
        Dot(p, px, y, dragging_ == part ? 9 : 7, theme.accent);
        Dot(p, px, y, 4, theme.surface);
    };
    thumb(x, 0);
    if (Range())
    {
        thumb(end, 1);
    }
    int w = FieldWidth();
    for (int i = 0; w && i < (Range() ? 2 : 1); ++i)
    {
        int left = r.Right() - w * ((Range() ? 2 : 1) - i);
        NimRect f{left + 1, r.y + 2, w - 2, r.h - 4};
        p.Fill(f, theme.panel);
        p.Stroke(f, edit_ == i ? theme.accent : theme.line);
        if (edit_ == i)
        {
            inputCaret_ = line_.Draw(p, f.Inset(2, 0), buffer_, document_.cursor, theme, focused_, theme.ink);
        }
        else
        {
            Label(p, f.Inset(2, 0), Format(i ? high_ : low_, precision_) + Get(L"unit"), theme.ink, 1);
        }
    }
}

void WSNumeric::FinishEdit()
{
    if (edit_ < 0)
    {
        return;
    }
    Commit(edit_, Parse(buffer_, edit_ ? high_ : low_));
    edit_ = -1;
    Notify(L"commit");
}

bool WSNumeric::EditKey(const WSInput& e)
{
    if (e.key == WSKey::Enter)
    {
        FinishEdit();
    }
    else if (e.text.find_first_not_of(L"-+.0123456789") == std::wstring::npos)
    {
        document_.Edit(buffer_, e, 32, copy);
    }
    return true;
}

bool WSNumeric::BeginDrag(const WSInput& e)
{
    FinishEdit();
    const auto r = bounds_;
    int x = e.x - r.x, w = FieldWidth();
    if (Time() && x < theme.row * 3)
    {
        if (x / theme.row == 1)
        {
            playing_ = !playing_;
            if (playing_ && low_ >= max_)
            {
                low_ = min_;
                StoreValues();
            }
            next_ = WSClock::now();
            Emit(playing_ ? L"play" : L"pause");
        }
        else
        {
            playing_ = false;
            Commit(0, low_ + (x < theme.row ? -step_ : step_));
            Notify(L"commit");
        }
        return true;
    }
    playing_ = false;
    if (w > 0 && x >= r.w - w * (Range() ? 2 : 1))
    {
        part_ = edit_ = (Range() && x >= r.w - w) ? 1 : 0;
        document_.Reset();
        buffer_ = Format(part_ ? high_ : low_, precision_);
        document_.cursor.SelectAll(buffer_.size());
        return true;
    }
    if (e.type == WSType::Double)
    {
        SetRange(resetLow_, resetHigh_);
        Notify(L"reset");
        return true;
    }
    startLow_ = low_;
    startHigh_ = high_;
    startX_ = e.x;
    int a = Position(low_), b = Position(high_);
    part_ = Range() && std::abs(e.x - b) <= std::abs(e.x - a) ? 1 : 0;
    if (a == b && e.x <= a)
    {
        part_ = 0;
    }
    dragging_ = Range() && e.x > a + 7 && e.x < b - 7 ? 2 : part_;
    return UpdateDrag(e);
}

// 拖动区间时使用按下瞬间的两个端点，避免多次取整逐渐改变间距。
bool WSNumeric::UpdateDrag(const WSInput& e)
{
    if (dragging_ < 0)
    {
        return false;
    }
    if (e.type == WSType::Release)
    {
        Notify(L"commit");
        dragging_ = -1;
        if (Relative())
        {
            low_ = Snap(0);
            StoreValues();
        }
        return true;
    }
    if (e.type == WSType::Move || e.Click())
    {
        auto t = Track();
        double perPixel = (max_ - min_) / t.w;
        if (dragging_ == 2)
        {
            double delta = std::clamp(std::round((e.x - startX_) * perPixel / step_) * step_, min_ - startLow_,
                                      max_ - startHigh_);
            low_ = startLow_ + delta;
            high_ = startHigh_ + delta;
            StoreValues();
        }
        else
        {
            Commit(part_, min_ + (e.x - t.x) * perPixel);
        }
        Notify(L"preview");
        return true;
    }
    return false;
}

bool WSNumeric::Handle(const WSInput& e)
{
    if (e.type == WSType::Cancel || e.key == WSKey::Escape)
    {
        if (dragging_ >= 0)
        {
            low_ = startLow_;
            high_ = startHigh_;
            StoreValues();
            Notify(L"cancel");
        }
        dragging_ = edit_ = -1;
        return true;
    }
    if (e.type == WSType::Blur)
    {
        FinishEdit();
        dragging_ = -1;
        return false;
    }

    if (edit_ >= 0 && e.type == WSType::Key)
    {
        return EditKey(e);
    }
    if (e.Click())
    {
        return BeginDrag(e);
    }

    int direction = 0;
    if (e.type == WSType::Wheel)
    {
        direction = -e.delta;
    }
    else if (e.key == WSKey::Left || e.key == WSKey::Down)
    {
        direction = -1;
    }
    else if (e.key == WSKey::Right || e.key == WSKey::Up)
    {
        direction = 1;
    }
    if (!direction)
    {
        return UpdateDrag(e);
    }

    part_ = Range() && e.shift ? 1 : 0;
    Commit(part_, (part_ ? high_ : low_) + step_ * direction);
    Notify(L"commit");
    if (Relative())
    {
        low_ = Snap(0);
        StoreValues();
    }
    return true;
}

bool WSNumeric::Tick(WSClock::time_point now)
{
    if (!playing_ || now < next_)
    {
        return false;
    }
    next_ = now + std::chrono::milliseconds(std::max(16, Integer(L"interval", 100)));
    Commit(0, low_ + step_);
    if (low_ >= max_)
    {
        playing_ = false;
    }
    Publish({L"frame", int(std::clamp(low_, -1e8, 1e8)), -1, Format(low_, precision_), low_, high_});
    return true;
}

bool WSNumeric::UpdateProperty(const std::wstring& key, const std::wstring&)
{
    if (key == L"value" || key == L"lower")
    {
        SetRange(Number(key, low_), high_);
        resetLow_ = low_;
        return true;
    }
    if (key == L"upper")
    {
        SetRange(low_, Number(key, high_));
        resetHigh_ = high_;
        return true;
    }
    return false;
}
