#pragma once
#include "WSColor.h"
#include "WSEditor.h"

// 弹层只保存草稿，确认后由表格统一写入模型和发送事件。
class WSColorPanel final
{
  public:
    enum class Action
    {
        None,
        Redraw,
        Apply,
        Cancel
    };
    WSColorPanel(const std::wstring& value, bool list, int index, const std::vector<std::wstring>& choices,
                 uint32_t fallback);
    NimRect Draw(NimCanvas& painter, const WSTheme& theme, NimRect client, NimRect anchor);
    Action Input(const WSInput& event);
    std::wstring Value() const;
    void SetCopy(const std::function<void(const std::wstring&)>& copy)
    {
        edit_->copy = copy;
    }

  private:
    void Pick(uint32_t color, bool updateText);
    void Adjust(int x, int y);
    void ShowValue();
    void DrawSpectrum(NimCanvas& p);
    bool ValidText() const;
    static uint32_t Hue(double position);
    std::vector<std::wstring> values_;
    std::vector<uint32_t> palette_;
    std::vector<NimRect> chips_;
    std::shared_ptr<WSClearEdit> edit_ = std::make_shared<WSClearEdit>();
    bool list_ = false, typing_ = false;
    int selected_ = 0, drag_ = 0;
    double hue_ = 0, saturation_ = 0, brightness_ = 1;
    uint32_t current_ = 0;
    NimRect area_{}, plane_{}, hueBar_{}, alphaBar_{}, ok_{}, cancel_{}, previous_{}, next_{}, add_{},
        remove_{};
};
