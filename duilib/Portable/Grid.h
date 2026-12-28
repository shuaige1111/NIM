#pragma once
#include "Canvas.h"
#include "core/WSTableData.h"

// 单元格与选中行归表格管理，列宽和整行滚动使用共享几何模型。
struct NimGrid : WSTableData::Geometry
{
    WSTableData::Table table;
    WSTableData::ViewFilter filter;
    int selected = -1, hover = -1, resize = -1, start = 0, initial = 0, drag = 0;
    void Present(WSTableData::Table data, const WSTableData::ViewFilter& state, bool reset);
    const WSTableData::Table& Displayed() const
    {
        return table;
    }
    const WSTableData::TableRow* Current() const;
    void Paint(NimCanvas& canvas, NimRect rect);
    void Scroll(int delta, bool horizontal);
    int Row(int y) const;
    int Column(int x) const;
    int Border(int x) const;
    void Resize(int index, int width);
    void Fit(NimCanvas& canvas, int index);
    std::wstring Copy() const;
    NimRect Thumb(bool horizontal) const;
};
