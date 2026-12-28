#pragma once
#include "WSWidget.h"

class WS_UI_API WSColor : public WSWidget
{
  public:
    uint32_t Sample(double t) const;
    static bool Valid(const std::wstring& value, bool list = false);
    static std::wstring Hex(uint32_t value);
    static uint32_t ParseHex(const std::wstring& value, uint32_t fallback);
    uint32_t Value() const
    {
        return value_;
    }
    bool AcceptsText() const override
    {
        return editing_;
    }

  protected:
    explicit WSColor(const std::wstring& type) : WSWidget(type)
    {
    }
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;

  private:
    uint32_t value_ = 0;
    double position_ = 0;
    int drag_ = 0;
    std::wstring hex_;
    bool editing_ = false;
    std::vector<uint32_t> stops_;
    void FormatColor();
};

class WS_UI_API WSColorPicker final : public WSColor
{
  public:
    WSColorPicker() : WSColor(L"WSColorPicker")
    {
    }
};

class WS_UI_API WSColorRamp final : public WSColor
{
  public:
    WSColorRamp() : WSColor(L"WSColorRamp")
    {
    }
};
