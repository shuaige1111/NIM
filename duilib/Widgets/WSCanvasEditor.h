#pragma once
#include "WSLayout.h"

// 保留自由定位坐标，切换到自动布局后，设计器和应用按同一套规则分配空间。
class WS_UI_API WSCanvasEditor final : public WSWidget
{
  public:
    WSCanvasEditor() : WSWidget(L"WSCanvasEditor")
    {
    }
    void SetLayoutItems(std::vector<WSLayoutItem> items);
    void SetPage(int page);
    void SetPositions(std::vector<NimRect> positions);
    void Arrange(NimRect rect, size_t count) override;
    NimRect Slot(size_t index) const override;
    void Place(size_t index, NimRect rect);
    std::wstring Positions() const;
    static bool ParsePositions(const std::wstring& text, std::vector<NimRect>& result);

  private:
    bool layoutDirty_ = true;
    std::vector<NimRect> slots_, arranged_;
    std::vector<WSLayoutItem> layoutItems_;
    std::vector<size_t> visible_;
    void ArrangeLinear(NimRect area, bool vertical, int gap);
    void ArrangeGrid(NimRect area, int gap);
    void ArrangeWrap(NimRect area, int gap, bool form);
    void ArrangeAnchors(NimRect area);
    void PlaceItem(size_t index, NimRect allocation);
    bool UpdateProperty(const std::wstring& key, const std::wstring& value) override;
    void Draw(NimCanvas& p) override;
    void Load() override;
};
