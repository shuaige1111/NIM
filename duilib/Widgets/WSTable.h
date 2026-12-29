#pragma once
#include "WSText.h"
#include "WSModel.h"

class WS_UI_API WSTable : public WSWidget
{
    friend class WSAccessibleAdapter;

  public:
    using WSRow = std::vector<std::wstring>;
    using WSReader = std::function<WSRow(size_t)>;

    // 行号使用数据源索引，-1 表示表头。返回 false 时继续使用默认绘制。
    using WSCellPainter = std::function<bool(NimCanvas&, NimRect, int, int, const std::wstring&)>;
    // 自定义表头返回命令名称，空字符串表示继续处理排序、筛选和列宽调整。
    using WSHeaderHit = std::function<std::wstring(NimRect, int, const WSInput&)>;
    WSCellPainter paintCell;
    WSHeaderHit headerHit;
    void SetModel(const std::shared_ptr<WSAbstractItemModel>& model,
                  const std::shared_ptr<WSSelectionModel>& selection = {});
    void SetColumnDelegate(int column, WSItemDelegate delegate);
    void SetRowDelegate(int row, WSItemDelegate delegate);
    void ClearRowDelegates();
    void ScrollToRow(int index);
    bool CanPaste() const override
    {
        return AcceptsText() || (selected >= 0 && Flag(L"editable", tag == L"WSPropertyGrid"));
    }
    bool UpdateCell(int row, int column, const std::wstring& value);
    std::wstring SaveColumns() const;
    bool RestoreColumns(const std::wstring& state);
    void SetRows(std::vector<WSRow> rows);
    void VirtualRows(size_t count, WSReader reader);
    void Append(WSRow row);
    void Filter(std::wstring text, int column = -1);
    void FreezeRows(int rows);
    void SelectRange(int firstRow, int firstColumn, int lastRow, int lastColumn);
    std::wstring CopyRange() const;
    bool PasteRange(const std::wstring& data);
    // 用两列组成分组和数值，按当前筛选结果汇总。
    std::map<std::wstring, double> GroupTotals(int groupColumn, int valueColumn) const;
    bool MergeCells(int row, int column, int columns);
    void ClearMerges();
    bool AcceptsText() const override
    {
        return editing_ || filtering_;
    }

  protected:
    explicit WSTable(const std::wstring& type) : WSWidget(type)
    {
    }
    void Load() override;
    bool UpdateProperty(const std::wstring& key, const std::wstring& value) override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
    bool KeyInput(const WSInput& e);
    bool PointerInput(const WSInput& e);

  private:
    std::shared_ptr<WSAbstractItemModel> model_;
    std::shared_ptr<WSSelectionModel> selection_;
    WSConnection modelChange_, selectionChange_;
    std::map<int, WSItemDelegate> columns_, editors_;
    bool IsTree() const
    {
        return tag == L"WSLayerTree" || tag == L"WSTreeGrid";
    }
    void LoadColumnLayout();
    void SyncModel();
    void ApplyModelChange(const WSModelChange& change);
    void SyncSelection();
    void SelectRecord(bool extend);
    WSItemDelegate Delegate(int row, int column) const;
    bool DrawDelegate(NimCanvas& p, NimRect cell, int row, int column, const std::wstring& text);
    bool EditDelegate(int row, int column, const WSInput& e);
    int first_ = 0, left_ = 0, column_ = 0, sort_ = -1, filterColumn_ = -1, resize_ = -1, x_ = 0, initial_ = 0;
    bool desc_ = false, editing_ = false, filtering_ = false;
    std::vector<WSRow> rows_;
    std::vector<std::wstring> treeIds_;
    WSReader reader_;
    int count_ = 0;
    std::vector<int> order_, widths_;
    std::set<int> checked_, locked_, folded_;
    std::wstring filter_, buffer_, originalText_;
    WSTextDocument document_;
    WSTextLayout line_;
    bool EditKey(const WSInput& e);
    bool StepCell(int direction);
    int SpinHit(int row, int column, const WSInput& e) const;
    void PaintArrows(NimCanvas& p, NimRect cell, const WSItemDelegate& editor, const std::wstring& value) const;
    struct WSLayerParts
    {
        NimRect arrow;
        NimRect check;
        NimRect label;
        NimRect lock;
    };
    WSLayerParts LayerParts(int id, NimRect cell) const;
    void DrawLayer(NimCanvas& painter, int id, const WSLayerParts& parts) const;
    bool ToggleLayer(int id, NimRect cell, const WSInput& event);
    int Count() const;
    int Page() const;
    int Id(int i) const;
    int Depth(int i) const;
    WSRow Row(int id) const;
    void Rebuild();
    void Move(int delta);
    void Finish(bool save);
    int Width(int column) const;
    int Header() const;
    std::vector<NimRect> cells_;
    int frozen_ = 0, frozenRows_ = 0;
    int anchorRow_ = -1, anchorColumn_ = -1;
    bool rangeActive_ = false, selecting_ = false;
    std::vector<std::wstring> headers_;
    std::map<std::pair<int, int>, int> merges_;
    int Pinned() const;
    int VisualRow(int dataRow) const;
    int RowAt(int y) const;
    int ColumnAt(int row, int x) const;
    int Span(int row, int column) const;
    void GroupHeaders(NimCanvas& p);
    bool ValidateCell(int row, int column, const std::wstring& value) const;
};

// 支持虚拟行、冻结列和编辑，沿用 WSTable 的数据源和事件接口。
class WS_UI_API WSGridEx final : public WSTable
{
  public:
    WSGridEx() : WSTable(L"WSGridEx")
    {
    }
};

class WS_UI_API WSPropertyGrid final : public WSTable
{
  public:
    WSPropertyGrid() : WSTable(L"WSPropertyGrid")
    {
    }
};

class WS_UI_API WSLayerTree final : public WSTable
{
  public:
    WSLayerTree() : WSTable(L"WSLayerTree")
    {
    }
};

class WS_UI_API WSLogView final : public WSTable
{
  public:
    WSLogView() : WSTable(L"WSLogView")
    {
    }
};

class WS_UI_API WSNotificationCenter final : public WSTable
{
  public:
    WSNotificationCenter() : WSTable(L"WSNotificationCenter")
    {
    }
};

class WS_UI_API WSTreeGrid final : public WSTable
{
  public:
    WSTreeGrid() : WSTable(L"WSTreeGrid")
    {
    }
};
