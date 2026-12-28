#include "NimDateTime.h"
#include <cwchar>
#include <iterator>

bool NimDateTime::Valid() const noexcept
{
    constexpr int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year < 1601 || year > 9999 || month < 1 || month > 12) return false;
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return day > 0 && day <= days[month - 1] + (month == 2 && leap) && hour >= 0 && hour < 24 && minute >= 0 &&
           minute < 60 && second >= 0 && second < 60;
}

std::wstring NimDateTime::Format(bool includeTime) const
{
    if (!Valid()) return {};
    wchar_t text[24]{};
    std::swprintf(text, std::size(text), includeTime ? L"%04d-%02d-%02d %02d:%02d:%02d" : L"%04d-%02d-%02d",
                  year, month, day, hour, minute, second);
    return text;
}

// 严格区分日期和完整时间，空值或非法日期交给调用方处理。
std::optional<NimDateTime> NimDateTime::Parse(std::wstring_view text) noexcept
{
    if ((text.size() != 10 && text.size() != 19) || text[4] != L'-' || text[7] != L'-') return std::nullopt;
    auto number = [text](size_t offset, size_t count = 2) {
        int value = 0;
        for (auto ch : text.substr(offset, count)) {
            if (ch < L'0' || ch > L'9') return -1;
            value = value * 10 + ch - L'0';
        }
        return value;
    };
    NimDateTime result{number(0, 4), number(5), number(8)};
    if (text.size() == 19) {
        if (text[10] != L' ' || text[13] != L':' || text[16] != L':') return std::nullopt;
        result.hour = number(11);
        result.minute = number(14);
        result.second = number(17);
    }
    if (!result.Valid()) return std::nullopt;
    return result;
}
