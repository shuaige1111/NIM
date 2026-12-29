#include "WSEditor.h"
#include "core/NimDateTime.h"
#include <ctime>

bool WSEditor::Date(const std::wstring& value)
{
    return value.size() == 10 && NimDateTime::Parse(value).has_value();
}

void WSEditor::ResetPicker()
{
    if (tag != L"WSDateRangePicker" && tag != L"WSCalendar")
    {
        return;
    }

    rangeStart_.clear();
    if (auto start = NimDateTime::Parse(text.substr(0, 10)))
    {
        year_ = start->year;
        month_ = start->month;
        return;
    }

    const auto now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    year_ = local.tm_year + 1900;
    month_ = local.tm_mon + 1;
}

bool WSEditor::ShowPicker() const
{
    if ((tag == L"WSDateRangePicker" || tag == L"WSCalendar"))
    {
        return bounds_.h >= 9 * theme.row && bounds_.w >= 196;
    }
    return tag == L"WSTimePicker" && bounds_.h >= 3 * theme.row && bounds_.w >= 180;
}

// 以周一为第一列。按公历直接计算，避免时区与夏令时改变日期。
int WSEditor::FirstWeekday() const
{
    constexpr int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    const int year = year_ - int(month_ < 3);
    return (year + year / 4 - year / 100 + year / 400 + offsets[month_ - 1]) % 7;
}

void WSEditor::DrawCalendar(NimCanvas& painter) const
{
    const auto area = bounds_;
    const int height = theme.row;
    int top = area.y + height;
    Button(painter, {area.x, top, height, height}, L"‹");
    Button(painter, {area.Right() - height, top, height, height}, L"›");
    const auto title = std::to_wstring(year_) + L" 年 " + std::to_wstring(month_) + L" 月";
    Label(painter, {area.x + height, top, area.w - 2 * height, height}, title, theme.ink, 1, true);

    top += height;
    const int width = area.w / 7;
    for (int i = 0; i < 7; ++i)
    {
        const std::wstring weekday(1, L"一二三四五六日"[i]);
        Label(painter, {area.x + i * width, top, width, height}, weekday, theme.muted, 1);
    }

    top += height;
    const auto dates = Split(text, L'~');
    const int first = FirstWeekday();
    for (int day = 1; day <= 31; ++day)
    {
        const NimDateTime date{year_, month_, day};
        if (!date.Valid())
        {
            break;
        }
        const int cell = first + day - 1;
        NimRect rect{area.x + cell % 7 * width, top + cell / 7 * height, width, height};
        const auto value = date.Format(false);
        bool endpoint = value == rangeStart_ || (tag == L"WSCalendar" && text == value);
        if (rangeStart_.empty() && dates.size() == 2)
        {
            endpoint = value == dates.front() || value == dates.back();
            if (dates.front() < value && value < dates.back())
            {
                painter.Fill(rect, theme.tint);
            }
        }
        Button(painter, rect, std::to_wstring(day), endpoint);
    }
}

// 第一次点击只选起点，第二次点击才修改表单，允许跨月逆向选择。
void WSEditor::PickDate(const WSInput& event)
{
    const int row = (event.y - bounds_.y) / theme.row;
    if (row == 1 || event.type == WSType::Wheel)
    {
        int direction = event.delta;
        if (event.Click())
        {
            if (event.x < bounds_.x + theme.row)
            {
                direction = -1;
            }
            else if (event.x >= bounds_.Right() - theme.row)
            {
                direction = 1;
            }
        }
        const int month = std::clamp(year_ * 12 + month_ - 1 + direction, 1601 * 12, 9999 * 12 + 11);
        year_ = month / 12;
        month_ = month % 12 + 1;
        return;
    }

    const int column = (event.x - bounds_.x) / (bounds_.w / 7);
    if (row < 3 || row >= 9 || column >= 7)
    {
        return;
    }

    const int day = (row - 3) * 7 + column - FirstWeekday() + 1;
    const NimDateTime date{year_, month_, day};
    if (!date.Valid())
    {
        return;
    }
    const auto value = date.Format(false);
    if (tag == L"WSCalendar")
    {
        text = value;
        document_.Reset(text.size());
        props_[L"text"] = text;
        Commit();
        return;
    }
    if (rangeStart_.empty())
    {
        rangeStart_ = value;
        Emit(L"preview", 0, value);
        return;
    }
    text = std::min(rangeStart_, value) + L"~" + std::max(rangeStart_, value);
    rangeStart_.clear();
    document_.Reset(text.size());
    props_[L"text"] = text;

    Commit();
}

void WSEditor::DrawClock(NimCanvas& painter) const
{
    const auto value = !text.empty() && Valid() ? text : L"00:00:00";
    const int width = bounds_.w / 3;
    const int top = bounds_.y + theme.row;
    const int height = 2 * theme.row;
    for (int i = 0; i < 3; ++i)
    {
        const int left = bounds_.x + i * width;
        const auto digits = value.size() > size_t(i * 3) ? value.substr(i * 3, 2) : L"00";
        Button(painter, {left, top, 20, height}, L"−");
        Label(painter, {left + 20, top, width - 40, height}, digits, theme.ink, 1, true);
        Button(painter, {left + width - 20, top, 20, height}, L"+");
    }
}

void WSEditor::PickTime(const WSInput& event)
{
    const int width = bounds_.w / 3;
    const int column = (event.x - bounds_.x) / width;
    if (column >= 3)
    {
        return;
    }
    int delta = -event.delta;
    if (event.Click())
    {
        const int x = (event.x - bounds_.x) % width;
        if (x >= 20 && x < width - 20)
        {
            return;
        }
        delta = x < 20 ? -1 : 1;
    }

    if (text.empty() || !Valid())
    {
        text = L"00:00:00";
    }
    if (text.size() == 5)
    {
        text += L":00";
    }
    const int limit = column == 0 ? 24 : 60;
    const size_t start = column * 3;
    const int next = (std::stoi(text.substr(start, 2)) + delta % limit + limit) % limit;
    text.replace(start, 2, (next < 10 ? L"0" : L"") + std::to_wstring(next));
    document_.Reset(text.size());
    props_[L"text"] = text;

    Commit();
}
