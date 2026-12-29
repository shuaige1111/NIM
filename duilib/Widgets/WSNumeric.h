#pragma once
#include "WSText.h"

class WS_UI_API WSNumeric : public WSWidget
{
    friend class WSAccessibleAdapter;

  public:
    double Value() const
    {
        return low_;
    }
    void SetValue(double value)
    {
        SetRange(value, Upper());
    }
    double Upper() const
    {
        return high_;
    }
    void SetRange(double lower, double upper);
    bool Animated() const override
    {
        return playing_;
    }
    bool Tick(WSClock::time_point now) override;
    bool AcceptsText() const override
    {
        return edit_ >= 0;
    }

  protected:
    explicit WSNumeric(const std::wstring& type) : WSWidget(type)
    {
    }
    void Load() override;
    bool UpdateProperty(const std::wstring& key, const std::wstring&) override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
    bool EditKey(const WSInput& e);
    bool BeginDrag(const WSInput& e);
    bool UpdateDrag(const WSInput& e);

  private:
    friend class WSSpinBox;
    bool Range() const
    {
        return tag == L"WSRangeSlider";
    }
    bool Time() const
    {
        return tag == L"WSTimeline";
    }
    bool Relative() const
    {
        return tag == L"WSAdjustSlider";
    }
    void Commit(int part, double value);
    void StoreValues();
    int FieldWidth() const;
    NimRect Track() const;
    double Snap(double value) const;
    int Position(double value) const;
    void Notify(const std::wstring& action);
    void FinishEdit();
    double min_ = 0, max_ = 100, low_ = 0, high_ = 100, step_ = 1, gap_ = 0, startLow_ = 0, startHigh_ = 0;
    int dragging_ = -1, edit_ = -1, startX_ = 0, precision_ = 0, part_ = 0;
    bool playing_ = false;
    WSTextDocument document_;
    WSTextLayout line_;
    std::wstring buffer_;
    double resetLow_ = 0, resetHigh_ = 100;
    WSClock::time_point next_{};
};

class WS_UI_API WSSlider final : public WSNumeric
{
  public:
    WSSlider() : WSNumeric(L"WSSlider")
    {
    }
};

class WS_UI_API WSRangeSlider final : public WSNumeric
{
  public:
    WSRangeSlider() : WSNumeric(L"WSRangeSlider")
    {
    }
};

class WS_UI_API WSAdjustSlider final : public WSNumeric
{
  public:
    WSAdjustSlider() : WSNumeric(L"WSAdjustSlider")
    {
    }
};

class WS_UI_API WSSpinBox final : public WSNumeric
{
  public:
    enum class ButtonLayout
    {
        Sides,
        Right
    };

    WSSpinBox();
    void SetButtonLayout(ButtonLayout layout);
    ButtonLayout GetButtonLayout() const
    {
        return layout_;
    }
    bool Animated() const override
    {
        return repeat_ != 0;
    }
    bool Tick(WSClock::time_point now) override;

  private:
    void Load() override;
    bool UpdateProperty(const std::wstring& key, const std::wstring& value) override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& event) override;
    int SpinHit(int x, int y) const;
    void StepSpin(int direction);
    ButtonLayout layout_ = ButtonLayout::Sides;
    int repeat_ = 0;
};

class WS_UI_API WSTimeline final : public WSNumeric
{
  public:
    WSTimeline() : WSNumeric(L"WSTimeline")
    {
    }
};
