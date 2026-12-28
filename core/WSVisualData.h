#pragma once
#include "NimCoreExport.h"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// 图表和二维码只保存数据，平台渲染器负责把它们画出来。
class WSVisualData final
{
  public:
    enum class ChartType
    {
        Bar,
        Pie,
        Line
    };
    using Series = std::vector<std::pair<std::wstring, double>>;

    struct Chart
    {
        Series points;
        double total = 0;
        double peak = 0;
    };

    static NIM_CORE_API Chart Fit(const Series& series, std::size_t limit, const std::wstring& otherLabel);

    class QrCode
    {
      public:
        NIM_CORE_API bool Encode(const std::string& utf8);
        NIM_CORE_API int Size() const noexcept;
        NIM_CORE_API bool IsDark(int x, int y) const noexcept;

      private:
        std::vector<std::uint8_t> matrix_;
    };
};
