#include "WSNumeric.h"
#include "WSSpinArrows.h"
#include <limits>

WSSpinBox::WSSpinBox() : WSNumeric(L"WSSpinBox")
{
    props_[L"buttonlayout"] = L"sides";
}

void WSSpinBox::Load()
{
    UpdateProperty(L"buttonlayout", Get(L"buttonlayout"));
    WSNumeric::Load();
}

void WSSpinBox::SetButtonLayout(ButtonLayout layout)
{
    Set(L"buttonlayout", layout == ButtonLayout::Right ? L"right" : L"sides");
}

// 只更新按钮布局和命中区域，保留正在输入的文本、光标位置和数值。
bool WSSpinBox::UpdateProperty(const std::wstring& key, const std::wstring& value)
{
    if (key != L"buttonlayout")
    {
        return WSNumeric::UpdateProperty(key, value);
    }
    repeat_ = 0;
    layout_ = value == L"right" ? ButtonLayout::Right : ButtonLayout::Sides;
    props_[key] = layout_ == ButtonLayout::Right ? L"right" : L"sides";
    return true;
}

bool WSSpinBox::Tick(WSClock::time_point now)
{
    if (!repeat_ || now < next_ || SpinHit(mouseX_, mouseY_) != repeat_)
    {
        return false;
    }
    next_ = now + std::chrono::milliseconds(85);
    auto before = low_;
    Commit(0, low_ + repeat_ * step_);
    if (before == low_)
    {
        repeat_ = 0;
        return true;
    }
    Publish({L"commit", 0, -1, Format(low_, precision_), low_, high_});
    return true;
}

// 两种布局分别做命中判断，点击输入区不会误触加减。
int WSSpinBox::SpinHit(int x, int y) const
{
    if (layout_ == ButtonLayout::Right)
    {
        return WSSpinArrows::Hit(bounds_.Inset(1, 1), x, y);
    }
    if (!bounds_.Has(x, y))
    {
        return 0;
    }
    const int button = std::min(theme.row, bounds_.w / 3);
    return x < bounds_.x + button ? -1 : x >= bounds_.Right() - button ? 1 : 0;
}

void WSSpinBox::Draw(NimCanvas& p)
{
    const auto r = bounds_;
    const bool right = layout_ == ButtonLayout::Right;
    NimRect field{};
    if (right)
    {
        auto area = r.Inset(1, 1);
        const int hover = SpinHit(mouseX_, mouseY_);
        const bool increase = low_ < max_;
        const bool decrease = low_ > min_;
        WSSpinArrows::Paint(p, area, theme, hover, hover == repeat_ ? repeat_ : 0, increase, decrease);
        p.Stroke(r, edit_ >= 0 || focused_ ? theme.accent : theme.line);
        field = {area.x + 7, area.y, area.w - WSSpinArrows::Width(area) - 13, area.h};
    }
    else
    {
        const int button = std::min(theme.row, r.w / 3);
        Button(p, {r.x, r.y, button, r.h}, L"−");
        Button(p, {r.Right() - button, r.y, button, r.h}, L"+");
        auto middle = r.Inset(button + 1, 2);
        p.Stroke(middle, edit_ >= 0 ? theme.accent : theme.line);
        field = middle.Inset(2, 0);
    }
    if (field.w <= 0)
    {
        return;
    }
    std::wstring number = edit_ < 0 ? Format(low_, precision_) + Get(L"unit") : buffer_;
    int offset = 0;
    if (edit_ >= 0 && replaceText_)
    {
        p.Fill(field.Inset(0, 3), theme.tint);
    }
    if (edit_ >= 0 && !replaceText_)
    {
        number.insert(std::min(caret_, number.size()), L"│");
        offset = std::max(0, p.Width(number.substr(0, caret_ + 1), theme.font) + 3 - field.w);
    }
    p.Save(field);
    if (!right && edit_ < 0)
    {
        Label(p, field, number, theme.ink, 1);
    }
    else
    {
        Label(p, {field.x - offset, field.y, std::max(field.w, p.Width(number, theme.font) + 6), field.h},
              number);
    }
    p.Restore();
}

// 在输入过程中点箭头，以当前输入为起点，只发出一次最终值通知。
void WSSpinBox::StepSpin(int direction)
{
    const double value = edit_ < 0 ? low_ : Parse(buffer_, low_);
    edit_ = -1;
    const auto before = low_;
    Commit(0, value + step_ * direction);
    if (low_ != before)
    {
        Notify(L"commit");
    }
}

bool WSSpinBox::Handle(const WSInput& e)
{
    if (e.type == WSType::Cancel || e.key == WSKey::Escape)
    {
        repeat_ = 0;
        edit_ = -1;
        return true;
    }
    if (e.type == WSType::Release || e.type == WSType::Leave)
    {
        repeat_ = 0;
        return true;
    }
    if (e.type == WSType::Blur || e.key == WSKey::Enter)
    {
        repeat_ = 0;
        if (edit_ >= 0)
        {
            auto value = Parse(buffer_, std::numeric_limits<double>::quiet_NaN());
            edit_ = -1;
            if (std::isfinite(value))
            {
                Commit(0, value);
                Notify(L"commit");
            }
            else
            {
                Emit(L"invalid", 0, buffer_);
            }
        }
        return true;
    }
    if (e.Click())
    {
        repeat_ = SpinHit(e.x, e.y);
        if (repeat_)
        {
            StepSpin(repeat_);
            next_ = WSClock::now() + std::chrono::milliseconds(430);
            return true;
        }
        if (edit_ < 0)
        {
            buffer_ = Format(low_, precision_);
            edit_ = part_ = 0;
        }
        caret_ = buffer_.size();
        replaceText_ = true;
        return true;
    }
    if (e.type == WSType::Wheel || e.key == WSKey::Up || e.key == WSKey::Down)
    {
        StepSpin(e.type == WSType::Wheel ? -e.delta : e.key == WSKey::Up ? 1 : -1);
        return true;
    }
    if (edit_ < 0 && (e.key == WSKey::Left || e.key == WSKey::Right))
    {
        StepSpin(e.key == WSKey::Left ? -1 : 1);
        return true;
    }
    if (e.type != WSType::Key)
    {
        return false;
    }
    if (e.key == WSKey::Copy && copy)
    {
        copy(edit_ >= 0 ? buffer_ : Format(low_, precision_));
        return true;
    }
    if (edit_ < 0)
    {
        if (e.text.empty() && e.key != WSKey::SelectAll)
        {
            return false;
        }
        buffer_ = Format(low_, precision_);
        caret_ = buffer_.size();
        edit_ = part_ = 0;
        replaceText_ = true;
    }
    if (e.key == WSKey::SelectAll)
    {
        replaceText_ = true;
    }
    else if (e.key == WSKey::Home || e.key == WSKey::Left)
    {
        caret_ = e.key == WSKey::Home || replaceText_ || !caret_ ? 0 : caret_ - 1;
        replaceText_ = false;
    }
    else if (e.key == WSKey::End || e.key == WSKey::Right)
    {
        caret_ = e.key == WSKey::End || replaceText_ ? buffer_.size() : std::min(buffer_.size(), caret_ + 1);
        replaceText_ = false;
    }
    else if (e.key == WSKey::Back || e.key == WSKey::Delete)
    {
        if (replaceText_)
        {
            buffer_.clear();
            caret_ = 0;
        }
        else if (e.key == WSKey::Back && caret_ > 0)
        {
            buffer_.erase(--caret_, 1);
        }
        else if (e.key == WSKey::Delete && caret_ < buffer_.size())
        {
            buffer_.erase(caret_, 1);
        }
        replaceText_ = false;
    }
    else if (!e.text.empty() && e.text.find_first_not_of(L"-+.0123456789") == std::wstring::npos &&
             (replaceText_ ? 0 : buffer_.size()) + e.text.size() <= 32)
    {
        if (replaceText_)
        {
            buffer_.clear();
            caret_ = 0;
            replaceText_ = false;
        }
        buffer_.insert(caret_, e.text);
        caret_ += e.text.size();
    }
    return true;
}
