#pragma once
#include "duilib/UIlib.h"
#include "duilib/Widgets/WSWidget.h"

class UILIB_API WSHost final : public ui::Box
{
  public:
    explicit WSHost(std::shared_ptr<WSWidget> widget);
    ~WSHost() override;
    std::shared_ptr<WSWidget> Widget() const { return widget_; }
    void FinishAttributes();
    void SetAttribute(const std::wstring& key, const std::wstring& value) override;
    void SetPos(ui::UiRect rect) override;
    void SetInternVisible(bool visible = true) override;
    void Paint(ui::IRenderContext* dc, const ui::UiRect& clip) override;
    void HandleMessage(ui::EventArgs& e) override;
    UINT GetControlFlags() const override { return UIFLAG_TABSTOP; }

  private:
    std::shared_ptr<WSWidget> widget_;
    WSWidget::WSProps attributes_;
    bool initialized_ = false;
    bool arrange_ = true;
    nbase::WeakCallbackFlag timer_;
    bool ticking_ = false, hover_ = false;
    void Tick();
    void ArrangeSlots();
    void CopyText(const std::wstring& value);
    std::wstring PasteText();
};
