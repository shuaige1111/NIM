#pragma once
#include "duilib/UIlib.h"
#include "core/WSTableData.h"

// 按行标识保留选中状态，排序和双击事件交给宿主。
class UILIB_API WSGrid final : public ui::Control, private WSTableData::Geometry
{
  public:
    using Tone = WSTableData::Tone;
    using TableRow = WSTableData::TableRow;
    using Table = WSTableData::Table;
    using ViewFilter = WSTableData::ViewFilter;
    std::function<void(int)> sortBy;
    std::function<void(TableRow, int, bool)> pick;
    std::function<void(TableRow)> context;
    const TableRow* Current() const;
    const Table& Displayed() const
    {
        return table_;
    }
    void Present(Table data, const ViewFilter& view, bool reset);
    void Copy();
    void Paint(ui::IRenderContext* dc, const ui::UiRect& clip) override;
    void HandleMessage(ui::EventArgs& e) override;
    UINT GetControlFlags() const override
    {
        return UIFLAG_TABSTOP;
    }
    void SetPos(ui::UiRect rect) override;

  private:
    Table table_;
    ViewFilter state_;
    int current_ = -1, column_ = 0;
    int drag_ = 0, start_ = 0, previous_ = 0, hover_ = -1;
    int resizing_ = -1;
    int BorderAt(int x) const;
    void ResizeColumn(int index, int width);
    void FitColumn(int index);
    void Layout();
    void Move(int x, int y);
    ui::UiRect Thumb(bool horizontal) const;
    static COLORREF Ink(Tone tone);
};
