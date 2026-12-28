#pragma once
#include "WSWidget.h"

class WS_UI_API WSNumeric : public WSWidget
{
  public:
    double Value() const { return low_; }
    double Upper() const { return high_; }
    void SetRange(double lower, double upper);
    bool Animated() const override { return playing_; }
    bool Tick(WSClock::time_point now) override;
    bool AcceptsText() const override { return edit_ >= 0; }

  protected:
    explicit WSNumeric(const std::wstring& type) : WSWidget(type) {}
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
    bool EditKey(const WSInput& e);
    bool BeginDrag(const WSInput& e);
    bool UpdateDrag(const WSInput& e);

  private:
    bool Range() const { return tag == L"WSRangeSlider"; }
    bool Spin() const { return tag == L"WSSpinBox"; }
    bool Time() const { return tag == L"WSTimeline"; }
    bool Relative() const { return tag == L"WSAdjustSlider"; }
    void Commit(int part, double value);
    int FieldWidth() const;
    NimRect Track() const;
    double Snap(double value) const;
    int Position(double value) const;
    void Notify(const std::wstring& action);
    void FinishEdit();
    double min_ = 0, max_ = 100, low_ = 0, high_ = 100, step_ = 1, gap_ = 0, startLow_ = 0, startHigh_ = 0;
    int dragging_ = -1, edit_ = -1, startX_ = 0, precision_ = 0, part_ = 0;
    bool playing_ = false;
    std::wstring buffer_;
    WSClock::time_point next_{};
};

class WS_UI_API WSSlider final : public WSNumeric
{
  public:
    WSSlider() : WSNumeric(L"WSSlider") {}
};

class WS_UI_API WSRangeSlider final : public WSNumeric
{
  public:
    WSRangeSlider() : WSNumeric(L"WSRangeSlider") {}
};

class WS_UI_API WSAdjustSlider final : public WSNumeric
{
  public:
    WSAdjustSlider() : WSNumeric(L"WSAdjustSlider") {}
};

class WS_UI_API WSSpinBox final : public WSNumeric
{
  public:
    WSSpinBox() : WSNumeric(L"WSSpinBox") {}
};

class WS_UI_API WSTimeline final : public WSNumeric
{
  public:
    WSTimeline() : WSNumeric(L"WSTimeline") {}
};
