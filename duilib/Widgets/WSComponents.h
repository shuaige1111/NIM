#pragma once
#include "WSOverlay.h"
#include "WSEditor.h"
class WS_UI_API WSActionButton : public WSWidget
{
  public:
    bool Checked() const;
    bool Animated() const override;
    bool Tick(WSClock::time_point now) override;
    void Activate();
    using Presenter = std::function<bool(WSActionButton&, const std::vector<std::wstring>&, WSOverlay::Result)>;
    static void SetPresenter(Presenter presenter);

  protected:
    explicit WSActionButton(const std::wstring& type) : WSWidget(type)
    {
    }
    void Draw(NimCanvas& p) override;
    void Load() override;
    bool Handle(const WSInput& e) override;
    bool UpdateProperty(const std::wstring& name, const std::wstring& value) override;

  private:
    bool checked_ = false;
    bool down_ = false;
    bool over_ = false;
    WSAnimation hover_;
    void Choose(int i);
    void Expand();
};

class WS_UI_API WSPanelBase : public WSWidget
{
  public:
    void Arrange(NimRect area, size_t children) override;
    NimRect Slot(size_t index) const override;
    bool Animated() const override;
    bool Tick(WSClock::time_point now) override;
    bool Expanded() const;

  protected:
    explicit WSPanelBase(const std::wstring& type) : WSWidget(type)
    {
    }
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;

  private:
    std::vector<NimRect> slots_;
    bool expanded_ = true;
    double phase_ = 0;
};

class WS_UI_API WSInputField : public WSEditor
{
    friend class WSAccessibleAdapter;

  public:
    bool Validate() const;

  protected:
    explicit WSInputField(const std::wstring& type) : WSEditor(type)
    {
    }
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;

  private:
    void Suggest(bool all);
    bool Accept(const std::wstring& candidate, bool complete) const;
};

class WS_UI_API WSForm final : public WSPanelBase
{
  public:
    WSForm() : WSPanelBase(L"WSForm")
    {
    }
    using Validator = std::function<std::wstring(const std::wstring&)>;
    void Field(const std::wstring& key, const std::shared_ptr<WSWidget>& input, Validator validator = {});
    bool Validate();
    const std::map<std::wstring, std::wstring>& Errors() const;

  private:
    std::map<std::wstring, std::pair<std::weak_ptr<WSWidget>, Validator>> fields_;
    std::map<std::wstring, std::wstring> errors_;
};

class WS_UI_API WSButton final : public WSActionButton
{
  public:
    WSButton() : WSActionButton(L"WSButton")
    {
    }
};

class WS_UI_API WSIconButton final : public WSActionButton
{
  public:
    WSIconButton() : WSActionButton(L"WSIconButton")
    {
    }
};

class WS_UI_API WSToggleButton final : public WSActionButton
{
  public:
    WSToggleButton() : WSActionButton(L"WSToggleButton")
    {
    }
};

class WS_UI_API WSSplitButton final : public WSActionButton
{
  public:
    WSSplitButton() : WSActionButton(L"WSSplitButton")
    {
    }
};

class WS_UI_API WSButtonGroup final : public WSActionButton
{
  public:
    WSButtonGroup() : WSActionButton(L"WSButtonGroup")
    {
    }
};

class WS_UI_API WSMenuBar final : public WSActionButton
{
  public:
    WSMenuBar() : WSActionButton(L"WSMenuBar")
    {
    }
};

class WS_UI_API WSHyperlink final : public WSActionButton
{
  public:
    WSHyperlink() : WSActionButton(L"WSHyperlink")
    {
    }
};

class WS_UI_API WSRating final : public WSActionButton
{
  public:
    WSRating() : WSActionButton(L"WSRating")
    {
    }
};

class WS_UI_API WSPopup final : public WSActionButton
{
  public:
    WSPopup() : WSActionButton(L"WSPopup")
    {
    }
};

class WS_UI_API WSMessageBox final : public WSActionButton
{
  public:
    WSMessageBox() : WSActionButton(L"WSMessageBox")
    {
    }
};

class WS_UI_API WSDialog final : public WSActionButton
{
  public:
    WSDialog() : WSActionButton(L"WSDialog")
    {
    }
};

class WS_UI_API WSPopover final : public WSActionButton
{
  public:
    WSPopover() : WSActionButton(L"WSPopover")
    {
    }
};

class WS_UI_API WSTeachingTip final : public WSActionButton
{
  public:
    WSTeachingTip() : WSActionButton(L"WSTeachingTip")
    {
    }
};

class WS_UI_API WSBadge final : public WSPanelBase
{
  public:
    WSBadge() : WSPanelBase(L"WSBadge")
    {
    }
};

class WS_UI_API WSAvatar final : public WSPanelBase
{
  public:
    WSAvatar() : WSPanelBase(L"WSAvatar")
    {
    }
};

class WS_UI_API WSCard final : public WSPanelBase
{
  public:
    WSCard() : WSPanelBase(L"WSCard")
    {
    }
};

class WS_UI_API WSDivider final : public WSPanelBase
{
  public:
    WSDivider() : WSPanelBase(L"WSDivider")
    {
    }
};

class WS_UI_API WSExpander final : public WSPanelBase
{
  public:
    WSExpander() : WSPanelBase(L"WSExpander")
    {
    }
};

class WS_UI_API WSSkeleton final : public WSPanelBase
{
  public:
    WSSkeleton() : WSPanelBase(L"WSSkeleton")
    {
    }
};

class WS_UI_API WSFormItem final : public WSPanelBase
{
  public:
    WSFormItem() : WSPanelBase(L"WSFormItem")
    {
    }
};

class WS_UI_API WSDrawer final : public WSPanelBase
{
  public:
    WSDrawer() : WSPanelBase(L"WSDrawer")
    {
    }
};

class WS_UI_API WSInfoBar final : public WSPanelBase
{
  public:
    WSInfoBar() : WSPanelBase(L"WSInfoBar")
    {
    }
};

class WS_UI_API WSLoading final : public WSPanelBase
{
  public:
    WSLoading() : WSPanelBase(L"WSLoading")
    {
    }
};

class WS_UI_API WSToolTip final : public WSPanelBase
{
  public:
    WSToolTip() : WSPanelBase(L"WSToolTip")
    {
    }
};

class WS_UI_API WSAutoComplete final : public WSInputField
{
  public:
    WSAutoComplete() : WSInputField(L"WSAutoComplete")
    {
    }
};

class WS_UI_API WSTreeSelect final : public WSInputField
{
  public:
    WSTreeSelect() : WSInputField(L"WSTreeSelect")
    {
    }
};

class WS_UI_API WSCascader final : public WSInputField
{
  public:
    WSCascader() : WSInputField(L"WSCascader")
    {
    }
};

class WS_UI_API WSMaskedEdit final : public WSInputField
{
  public:
    WSMaskedEdit() : WSInputField(L"WSMaskedEdit")
    {
    }
};

class WS_UI_API WSIPAddressEdit final : public WSInputField
{
  public:
    WSIPAddressEdit() : WSInputField(L"WSIPAddressEdit")
    {
    }
};

class WS_UI_API WSHotkeyEdit final : public WSInputField
{
  public:
    WSHotkeyEdit() : WSInputField(L"WSHotkeyEdit")
    {
    }
};

class WS_UI_API WSUnitEdit final : public WSInputField
{
  public:
    WSUnitEdit() : WSInputField(L"WSUnitEdit")
    {
    }
};

class WS_UI_API WSCalendar final : public WSInputField
{
  public:
    WSCalendar() : WSInputField(L"WSCalendar")
    {
    }
};
