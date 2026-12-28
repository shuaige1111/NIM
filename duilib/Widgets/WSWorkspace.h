#pragma once
#include "WSWidget.h"

class WS_UI_API WSWorkspace : public WSWidget
{
  public:
    NimRect Slot(size_t i) const override
    {
        return i < slots_.size() ? slots_[i] : NimRect{};
    }
    void Arrange(NimRect r, size_t children) override;
    std::wstring SaveLayout() const;
    void RestoreLayout(const std::wstring& value);
    void Reopen(size_t index);

  protected:
    explicit WSWorkspace(const std::wstring& type) : WSWidget(type)
    {
    }
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;

  private:
    std::wstring mode_;
    std::vector<NimRect> slots_, labels_, grips_;
    std::set<int> closed_;
    std::vector<double> edges_;
    std::vector<int> order_;
    bool collapsed_ = false, vertical_ = false, floating_ = false;
    int drag_ = -1, startX_ = 0, startY_ = 0, offsetX_ = 0, offsetY_ = 0;
    int Count() const;
    void LayoutSplit(NimRect body, const std::vector<int>& open);
    bool DragDivider(const WSInput& event);
    bool PressDivider(const WSInput& event);
    void PressDock(const WSInput& event, NimRect title);
    void PressTab(const WSInput& event, int index);
    void LayoutTabs(NimRect body, const std::vector<int>& open);
};

class WS_UI_API WSMdiArea final : public WSWorkspace
{
  public:
    WSMdiArea() : WSWorkspace(L"WSMdiArea")
    {
    }
};

class WS_UI_API WSDockWidget final : public WSWorkspace
{
  public:
    WSDockWidget() : WSWorkspace(L"WSDockWidget")
    {
    }
};

class WS_UI_API WSSplitter final : public WSWorkspace
{
  public:
    WSSplitter() : WSWorkspace(L"WSSplitter")
    {
    }
};

class WS_UI_API WSToolBox final : public WSWorkspace
{
  public:
    WSToolBox() : WSWorkspace(L"WSToolBox")
    {
    }
};

class WS_UI_API WSTabBar final : public WSWorkspace
{
  public:
    WSTabBar() : WSWorkspace(L"WSTabBar")
    {
    }
};
