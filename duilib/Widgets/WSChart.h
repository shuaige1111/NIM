#pragma once
#include "WSWidget.h"
#include <tuple>

struct WSPoint
{
    double x = 0, y = 0, value = 0;
};

struct WSSeries
{
    std::wstring name;
    std::vector<WSPoint> points;
    uint32_t color = 0;
    std::wstring type;
    bool visible = true;
    bool rightAxis = false;
};

struct WSRange
{
    double left = 0, right = 1, bottom = 0, top = 1;
};

class WS_UI_API WSChart final : public WSWidget
{
    friend class WSAccessibleAdapter;

  public:
    WSChart();
    ~WSChart() override;
    void Data(std::vector<WSSeries> series);
    void Append(size_t series, WSPoint point, size_t maximum = 4096, bool follow = true);
    void AppendBatch(size_t series, const std::vector<WSPoint>& points, size_t maximum = 4096,
                     bool follow = true);
    static WSSeries Histogram(const std::vector<double>& values, int bins);
    void SetView(WSRange view);
    void SetDragEnabled(bool enabled);
    bool DragEnabled() const
    {
        return Flag(L"draggable");
    }
    WSRange View() const
    {
        return view_;
    }
    void Reset();
    std::string ExportSvg(int width, int height);
    std::vector<uint8_t> ExportPng(int width, int height) const;
    std::vector<uint8_t> ExportPdf(int width, int height) const;
    std::function<void(WSRange)> viewChanged;

  private:
    std::vector<uint8_t> ExportDocument(int width, int height, bool pdf) const;
    void PaintExport(NimCanvas& canvas, int width, int height) const;
    struct Line;
    class Storage;
    std::unique_ptr<Storage> data_;
    void FinishAppend(size_t series, size_t maximum, bool follow);
    int lineWidth_ = 2;
    bool UpdateProperty(const std::wstring& key, const std::wstring& value) override;
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
    void Zoom(const WSInput& e, NimRect plot);
    void PanOrSelect(const WSInput& e, NimRect plot);
    NimRect Plot() const;
    int X(double x) const;
    int Y(double y, bool rightAxis = false) const;
    using Stacks = std::map<std::tuple<double, bool, bool>, double>;
    Stacks stacks_;
    void DrawBoxes(NimCanvas& canvas, const Line& line);
    void DrawPolar(NimCanvas& canvas, const Line& line, double maximum);
    bool DrawSpecial(NimCanvas& p, const Line& line);
    void DrawAxes(NimCanvas& p, NimRect plot);
    void DrawCurve(NimCanvas& p, int x1, int y1, int x2, int y2, uint32_t color);
    void FitAxes();
    double LeftValue(double y) const;
    double RightValue(double y) const;
    void Series(NimCanvas& p, const Line& line, int index);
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
