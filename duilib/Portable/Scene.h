#pragma once
#include "Document.h"

class NimScene
{
    friend class WSAccessibleLinux;

  public:
    explicit NimScene(NimDocument& document) : document_(document)
    {
    }
    std::unique_ptr<NimNode> root, dialog;
    NimNode* Find(const std::wstring& name) const;
    void Replace(NimNode& host, std::unique_ptr<NimNode> child);
    void Open(std::unique_ptr<NimNode> content);
    void Dismiss();
    void Arrange(int width, int height);
    void Draw(NimCanvas& painter);
    NimRect LastPaint() const
    {
        return lastPaint_;
    }
    void Down(NimCanvas& painter, int x, int y, bool twice, bool right, bool shift = false, bool ctrl = false);
    bool AuxiliaryDown(int x, int y, bool right, bool shift, bool ctrl);
    void Motion(NimCanvas& painter, int x, int y);
    void Motion(NimCanvas& painter, int x, int y, bool shift, bool ctrl);
    void Up(int x, int y);
    void Wheel(int x, int y, int delta, bool horizontal);
    void Key(const NimInput& event);
    void Paste(const std::wstring& text);
    void CancelPointer();
    void Focus(NimNode* next);
    void Invalidate()
    {
        dirty = true;
    }
    bool nativeFrame = false;
    bool dirty = true;
    bool Editing() const
    {
        return focus_ && !focus_->readonly &&
               (focus_->Editable() || (focus_->widget && focus_->widget->AcceptsText()));
    }
    uintptr_t nativeWindow = 0;
    double nativeScale = 1;
    bool NeedsFrame() const
    {
        return dirty || *refresh_ || damage_->w > 0;
    }
    bool Animated() const
    {
        return !animated_.empty();
    }
    void TickWidgets();
    NimRect Cursor() const;
    std::function<void(const std::wstring&)> command, selection, copy;
    std::function<void()> paste;
    std::function<void(NimNode&, int)> sort;
    std::function<void(NimNode&, int, bool, bool)> pick;
    std::function<void(NimCanvas&, const NimNode&)> customDraw;
    std::function<void()> onFocus;
    std::function<void()> onClose, onMinimize, onMaximize;
    std::function<void(int, int)> moveWindow;
    int width = 0, height = 0;
    int CursorKind() const;
    uint64_t focusId = 0;

  private:
    NimDocument& document_;
    std::shared_ptr<bool> refresh_ = std::make_shared<bool>(false);
    NimRect lastPaint_{};
    std::shared_ptr<NimRect> damage_ = std::make_shared<NimRect>();
    std::vector<std::weak_ptr<WSWidget>> animated_;
    NimNode* focus_ = nullptr;
    NimNode* previousFocus_ = nullptr;
    NimNode* hot_ = nullptr;
    NimNode* pressed_ = nullptr;
    NimNode* popup_ = nullptr;
    NimRect list_;
    int over_ = -1, first_ = 0;
    void Activate(NimNode& node);
    void SelectItem(int i);
    void PaintNode(NimCanvas& painter, NimNode& node);
    void PaintChart(NimCanvas& painter, NimNode& node);
    void DrawList(NimCanvas& painter);
    void GridPress(NimCanvas& painter, NimNode& node, int x, int y, bool twice, bool right);
    void GridMotion(NimNode& node, int x, int y);
    void GridKey(NimNode& node, const NimInput& event);
    void Navigate(bool reverse);
    NimNode* Active() const
    {
        return dialog ? dialog.get() : root.get();
    }
};
