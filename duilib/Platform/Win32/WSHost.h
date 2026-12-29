#pragma once
#include "duilib/UIlib.h"
#include "duilib/Widgets/WSFoundation.h"

class UILIB_API WSHost final : public ui::Box
{
  public:
    explicit WSHost(std::shared_ptr<WSWidget> widget);
    ~WSHost() override;
    std::shared_ptr<WSWidget> Widget() const
    {
        return widget_;
    }
    void FinishAttributes();
    static bool RouteWindow(HWND window, UINT message, WPARAM key, LPARAM data);
    static void DrawOverlays(HWND window, ui::IRenderContext* context, const ui::UiRect& bounds);
    void SetAttribute(const std::wstring& key, const std::wstring& value) override;
    void SetPos(ui::UiRect rect) override;
    void SetInternVisible(bool visible = true) override;
    void Paint(ui::IRenderContext* dc, const ui::UiRect& clip) override;
    void HandleMessage(ui::EventArgs& e) override;
    UINT GetControlFlags() const override
    {
        return widget_->TabStop() ? UIFLAG_TABSTOP : 0;
    }

  private:
    std::shared_ptr<WSWidget> widget_;
    WSWidget::WSProps attributes_;
    WSConnection hostProperties_;
    static bool SharedAttribute(const std::wstring& name);
    void ApplyAttribute(const std::wstring& name, const std::wstring& value);
    bool initialized_ = false;
    bool arrange_ = true;
    bool hover_ = false;
    wchar_t highSurrogate_ = 0;
    void PositionInputMethod();
    void ArrangeSlots();
    void CopyText(const std::wstring& value);
    static std::wstring PasteText(HWND window);
};
