#pragma once
#include "WSWidget.h"

class WS_UI_API WSDisplay : public WSWidget
{
  public:
    bool Tick(WSClock::time_point now) override;
    bool Animated() const override
    {
        return tag == L"WSSpinner" || (tag == L"WSToast" && !hidden_ && Integer(L"duration", 3200) > 0);
    }

  protected:
    explicit WSDisplay(const std::wstring& type) : WSWidget(type)
    {
    }
    void Draw(NimCanvas& p) override;
    void Load() override;
    bool Handle(const WSInput& e) override;

  private:
    WSClock::time_point start_{};
    std::vector<double> values_;
    bool hidden_ = false;
    int phase_ = 0;
};

class WS_UI_API WSTaskProgress final : public WSDisplay
{
  public:
    WSTaskProgress() : WSDisplay(L"WSTaskProgress")
    {
    }
};

class WS_UI_API WSToast final : public WSDisplay
{
  public:
    WSToast() : WSDisplay(L"WSToast")
    {
    }
};

class WS_UI_API WSSpinner final : public WSDisplay
{
  public:
    WSSpinner() : WSDisplay(L"WSSpinner")
    {
    }
};

class WS_UI_API WSEmptyState final : public WSDisplay
{
  public:
    WSEmptyState() : WSDisplay(L"WSEmptyState")
    {
    }
};

class WS_UI_API WSStatistic final : public WSDisplay
{
  public:
    WSStatistic() : WSDisplay(L"WSStatistic")
    {
    }
};

class WS_UI_API WSGauge final : public WSDisplay
{
  public:
    WSGauge() : WSDisplay(L"WSGauge")
    {
    }
};

class WS_UI_API WSProgressRing final : public WSDisplay
{
  public:
    WSProgressRing() : WSDisplay(L"WSProgressRing")
    {
    }
};

class WS_UI_API WSSparkline final : public WSDisplay
{
  public:
    WSSparkline() : WSDisplay(L"WSSparkline")
    {
    }
};
