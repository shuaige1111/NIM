#pragma once
#include "NimCoreExport.h"
#include <string>
#include <optional>
#include <vector>

class WSTableData final
{
  public:
    enum class Tone
    {
        Normal,
        Muted,
        Key,
        Gain,
        Loss,
        Warning,
        Danger,
        Good
    };

    struct Cell
    {
        std::wstring text;
        Tone tone = Tone::Normal;
        std::optional<double> number = std::nullopt;
    };

    struct Column
    {
        std::wstring title;
        int width = 100;
        bool right = false;
    };

    struct TableRow
    {
        int recordId = 0;
        std::size_t index = 0;
        std::vector<Cell> cells;
        std::wstring identity{};
    };

    struct Table
    {
        std::vector<Column> columns;
        std::vector<TableRow> rows;
        int total = 0;
        int pages = 1;
    };

    struct ViewFilter
    {
        int sortColumn = -1;
        bool descending = false;
        int page = 1;
        int pageSize = 0;
    };

    struct Geometry
    {
        int x_ = 0, y_ = 0, maxX_ = 0, maxY_ = 0;
        int line_ = 36, head_ = 38, width_ = 0, height_ = 0, bar_ = 12;
        std::vector<int> edges_, columnWidths_;
        NIM_CORE_API void Reflow(const Table& table, int width, int height, int scale);
        static NIM_CORE_API int Ratio(int value, int numerator, int denominator);
    };

    // 数据源缺列时补空单元格，避免绘制和自动列宽访问越界。
    static NIM_CORE_API bool CompleteRows(Table& table);
};
