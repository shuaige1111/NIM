#pragma once
#include "WSWidget.h"

class WS_UI_API WSTable : public WSWidget
{
  public:
    using WSRow = std::vector<std::wstring>;
    using WSReader = std::function<WSRow(size_t)>;

    // 行号使用数据源索引，-1 表示表头。返回 false 时继续使用默认绘制。
    using WSCellPainter = std::function<bool(NimCanvas&, NimRect, int, int, const std::wstring&)>;
    // 自定义表头返回命令名称，空字符串表示继续处理排序、筛选和列宽调整。
    using WSHeaderHit = std::function<std::wstring(NimRect, int, const WSInput&)>;
    WSCellPainter paintCell;
    WSHeaderHit headerHit;
    void SetRows(std::vector<WSRow> rows);
    void VirtualRows(size_t count, WSReader reader);
    void Append(WSRow row);
    void Filter(std::wstring text, int column = -1);
    bool AcceptsText() const override { return editing_ || filtering_; }

  protected:
    explicit WSTable(const std::wstring& type) : WSWidget(type) {}
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
    bool KeyInput(const WSInput& e);
    bool PointerInput(const WSInput& e);

  private:
    int first_ = 0, left_ = 0, column_ = 0, sort_ = -1, filterColumn_ = -1, resize_ = -1, x_ = 0, initial_ = 0;
    bool desc_ = false, editing_ = false, filtering_ = false;
    std::vector<WSRow> rows_;
    WSReader reader_;
    int count_ = 0;
    std::vector<int> order_, widths_;
    std::set<int> checked_, locked_, folded_;
    std::wstring filter_, buffer_;
    struct WSLayerParts {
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
    int frozen_ = 0;
};

// 支持虚拟行、冻结列和编辑，沿用 WSTable 的数据源和事件接口。
class WS_UI_API WSGridEx final : public WSTable
{
  public:
    WSGridEx() : WSTable(L"WSGridEx") {}
};

class WS_UI_API WSPropertyGrid final : public WSTable
{
  public:
    WSPropertyGrid() : WSTable(L"WSPropertyGrid") {}
};

class WS_UI_API WSLayerTree final : public WSTable
{
  public:
    WSLayerTree() : WSTable(L"WSLayerTree") {}
};

class WS_UI_API WSLogView final : public WSTable
{
  public:
    WSLogView() : WSTable(L"WSLogView") {}
};

class WS_UI_API WSNotificationCenter final : public WSTable
{
  public:
    WSNotificationCenter() : WSTable(L"WSNotificationCenter") {}
};
