#pragma once
#include "WSWidget.h"

class WS_UI_API WSActions : public WSWidget
{
    friend class WSAccessibleAdapter;

  public:
    bool checked = false;

  protected:
    explicit WSActions(const std::wstring& type) : WSWidget(type)
    {
    }
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;

  private:
    std::vector<std::wstring> icons_, groups_;
    std::vector<uint32_t> colors_;
    int page_ = 0, first_ = 0;
    std::vector<NimRect> cells_;
    void Select(int index);
    bool Vertical() const;
    void SwitchPage(int page);
};

class WS_UI_API WSRibbonBar final : public WSActions
{
  public:
    WSRibbonBar() : WSActions(L"WSRibbonBar")
    {
    }
    void Arrange(NimRect bounds, size_t children) override;
    NimRect Slot(size_t index) const override;

  protected:
    void Draw(NimCanvas& painter) override;
    bool Handle(const WSInput& event) override;

  private:
    std::vector<NimRect> sections_;
    std::vector<std::wstring> captions_;
    int pageHeight_ = 0, captionHeight_ = 0;
};

class WS_UI_API WSStatusBar final : public WSActions
{
  public:
    WSStatusBar() : WSActions(L"WSStatusBar")
    {
    }
};

class WS_UI_API WSSegmented final : public WSActions
{
  public:
    WSSegmented() : WSActions(L"WSSegmented")
    {
    }
};

class WS_UI_API WSBreadcrumb final : public WSActions
{
  public:
    WSBreadcrumb() : WSActions(L"WSBreadcrumb")
    {
    }
};

class WS_UI_API WSSideNav final : public WSActions
{
  public:
    WSSideNav() : WSActions(L"WSSideNav")
    {
    }
};

class WS_UI_API WSSteps final : public WSActions
{
  public:
    WSSteps() : WSActions(L"WSSteps")
    {
    }
};

class WS_UI_API WSFloatingToolbar final : public WSActions
{
  public:
    WSFloatingToolbar() : WSActions(L"WSFloatingToolbar")
    {
    }
};

class WS_UI_API WSContextMenu final : public WSActions
{
  public:
    WSContextMenu() : WSActions(L"WSContextMenu")
    {
    }
};

class WS_UI_API WSSwitch final : public WSActions
{
  public:
    WSSwitch() : WSActions(L"WSSwitch")
    {
    }
};

class WS_UI_API WSLegend final : public WSActions
{
  public:
    WSLegend() : WSActions(L"WSLegend")
    {
    }
};
