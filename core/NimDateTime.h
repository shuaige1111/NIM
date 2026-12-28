#pragma once
#include "NimCoreExport.h"
#include <optional>
#include <string>
#include <string_view>

// 表单里使用当地日历时间，只有平台日期选择器负责转换系统类型。
struct NIM_CORE_API NimDateTime {
    int year = 1970;
    int month = 1;
    int day = 1;
    int hour = 0;
    int minute = 0;
    int second = 0;

    bool Valid() const noexcept;
    std::wstring Format(bool includeTime) const;
    static std::optional<NimDateTime> Parse(std::wstring_view text) noexcept;
};
