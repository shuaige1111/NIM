#pragma once
#include "WSText.h"

class WS_UI_API WSEditor : public WSWidget
{
    friend class WSAccessibleAdapter;

  public:
    bool AcceptsText() const override
    {
        return true;
    }
    bool Valid() const;
    std::set<int> checked;

  protected:
    explicit WSEditor(const std::wstring& type) : WSWidget(type)
    {
    }
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;

  private:
    WSTextDocument document_;
    WSTextLayout line_;
    int first_ = 0;
    bool selecting_ = false;
    std::vector<int> matches_;
    void Match();
    void Choose(int index);
    void Insert(const std::wstring& value);
    void Commit();
    bool List() const;
    static bool Date(const std::wstring& value);
    void ResetPicker();
    bool ShowPicker() const;
    int FirstWeekday() const;
    void DrawCalendar(NimCanvas& painter) const;
    void DrawClock(NimCanvas& painter) const;
    void PickDate(const WSInput& event);
    void PickTime(const WSInput& event);

    int year_ = 1970;
    int month_ = 1;
    std::wstring rangeStart_;
};

class WS_UI_API WSSearchBox final : public WSEditor
{
  public:
    WSSearchBox() : WSEditor(L"WSSearchBox")
    {
    }
};

class WS_UI_API WSClearEdit final : public WSEditor
{
  public:
    WSClearEdit() : WSEditor(L"WSClearEdit")
    {
    }
};

class WS_UI_API WSMultiSelect final : public WSEditor
{
  public:
    WSMultiSelect() : WSEditor(L"WSMultiSelect")
    {
    }
};

class WS_UI_API WSTagEdit final : public WSEditor
{
  public:
    WSTagEdit() : WSEditor(L"WSTagEdit")
    {
    }
};

class WS_UI_API WSExpressionEdit final : public WSEditor
{
  public:
    WSExpressionEdit() : WSEditor(L"WSExpressionEdit")
    {
    }
};

class WS_UI_API WSCommandPalette final : public WSEditor
{
  public:
    WSCommandPalette() : WSEditor(L"WSCommandPalette")
    {
    }
};

class WS_UI_API WSDateRangePicker final : public WSEditor
{
  public:
    WSDateRangePicker() : WSEditor(L"WSDateRangePicker")
    {
    }
};

class WS_UI_API WSTimePicker final : public WSEditor
{
  public:
    WSTimePicker() : WSEditor(L"WSTimePicker")
    {
    }
};
