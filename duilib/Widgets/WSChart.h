#pragma once
#include "WSWidget.h"

struct WSPoint {
    double x = 0, y = 0, value = 0;
};

struct WSSeries {
    std::wstring name;
    std::vector<WSPoint> points;
    uint32_t color = 0;
    std::wstring type;
    bool visible = true;
    bool rightAxis = false;
};

struct WSRange {
    double left = 0, right = 1, bottom = 0, top = 1;
};

class WS_UI_API WSChart final : public WSWidget
{
  public:
    WSChart() : WSWidget(L"WSChart") {}
    void Data(std::vector<WSSeries> series);
    void SetView(WSRange view);
    void SetDragEnabled(bool enabled);
    bool DragEnabled() const { return Flag(L"draggable"); }
    WSRange View() const { return view_; }
    void Reset();
    std::string ExportSvg(int width, int height);
    std::function<void(WSRange)> viewChanged;

  private:
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
    void Zoom(const WSInput& e, NimRect plot);
    void PanOrSelect(const WSInput& e, NimRect plot);
    NimRect Plot() const;
    int X(double x) const;
    int Y(double y, bool rightAxis = false) const;
    void DrawAxes(NimCanvas& p, NimRect plot);
    void DrawCurve(NimCanvas& p, int x1, int y1, int x2, int y2, uint32_t color);
    void FitAxes();
    double LeftValue(double y) const;
    double RightValue(double y) const;
    void Series(NimCanvas& p, const WSSeries& line, int index);
    std::vector<WSSeries> series_;
    WSRange full_, view_, start_;
    bool dual_ = false;
    double rightMin_ = 0;
    double rightMax_ = 1;
    enum class Gesture
    {
        Idle,
        Click,
        Pan,
        BoxZoom
    };
    Gesture gesture_ = Gesture::Idle;
    int sx_ = 0, sy_ = 0, nearest_ = -1, point_ = -1;
    double distance_ = 0;
    bool moved_ = false;
};
