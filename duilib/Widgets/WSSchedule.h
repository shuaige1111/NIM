#pragma once
#include "WSPaint.h"

class WS_UI_API WSRuler final : public WSWidget
{
  public:
    WSRuler() : WSWidget(L"WSRuler")
    {
    }
    void SetRange(double from, double to);
    void SetMarker(double position);

  private:
    double from_ = 0, to_ = 100, marker_ = 0;
    bool dragging_ = false;
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
};

class WS_UI_API WSMinimap final : public WSWidget
{
  public:
    WSMinimap() : WSWidget(L"WSMinimap")
    {
    }
    // 预览和可见区域均使用 0 到 1 的比例，宿主自己决定实际坐标。
    void SetViewport(double x, double y, double width, double height);
    std::function<void(NimCanvas&, NimRect)> preview;
    std::function<void(double, double, double, double)> moved;

  private:
    double x_ = 0, y_ = 0, w_ = .5, h_ = .5;
    bool dragging_ = false;
    double grabX_ = 0, grabY_ = 0;
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
};

class WS_UI_API WSGanttChart final : public WSWidget
{
  public:
    struct Task
    {
        std::wstring name;
        double start = 0, end = 1, progress = 0;
    };
    WSGanttChart() : WSWidget(L"WSGanttChart")
    {
    }
    bool SetTasks(std::vector<Task> tasks);
    const std::vector<Task>& Tasks() const
    {
        return tasks_;
    }
    void SetRange(double from, double to);

  private:
    double from_ = 0, to_ = 30;
    std::vector<Task> tasks_;
    int first_ = 0, grab_ = 0, part_ = 0;
    Task original_;
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
    int Left() const;
    int X(double value) const;
};
