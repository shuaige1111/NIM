#pragma once
#include "WSOverlay.h"
#include "WSWorkspace.h"

class WS_UI_API WSDockManager final : public WSWidget
{
  public:
    enum class Edge
    {
        Center,
        Left,
        Right,
        Top,
        Bottom,
        Float
    };
    WSDockManager() : WSWidget(L"WSDockManager")
    {
    }
    void Dock(size_t index, Edge edge);
    void ShowPanel(size_t index, bool visible);
    std::wstring SaveLayout() const;
    bool RestoreLayout(const std::wstring& data);
    void Arrange(NimRect bounds, size_t count) override;
    NimRect Slot(size_t index) const override;

  private:
    struct Panel
    {
        Edge edge = Edge::Center;
        bool visible = true;
        int x = 30, y = 30, size = 210;
        NimRect title{}, content{}, grip{};
    };
    std::vector<Panel> panels_;
    int drag_ = -1, resize_ = -1, x_ = 0, y_ = 0;
    Edge target_ = Edge::Center;
    void Load() override;
    bool Handle(const WSInput& e) override;
    void Draw(NimCanvas& p) override;
    void Place(Panel& panel, NimRect& rest);
};

class WS_UI_API WSNodeEditor final : public WSWidget
{
  public:
    struct Node
    {
        std::wstring id, title;
        double x = 0, y = 0;
    };
    WSNodeEditor() : WSWidget(L"WSNodeEditor")
    {
    }
    bool Add(Node node);
    bool Connect(const std::wstring& from, const std::wstring& to);
    bool Remove(const std::wstring& id);
    const std::vector<Node>& Nodes() const;
    const std::set<std::pair<std::wstring, std::wstring>>& Links() const;
    void Reset();

  private:
    std::vector<Node> nodes_;
    std::set<std::pair<std::wstring, std::wstring>> links_;
    int drag_ = -1, link_ = -1, x_ = 0, y_ = 0;
    double scale_ = 1, dx_ = 0, dy_ = 0;
    NimRect Rect(const Node& node) const;
    int Find(const std::wstring& id) const;
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
};
