#pragma once
#include "WSFoundation.h"
#include "WSPaint.h"

class WSColorPanel;

// 每个顶层窗口独立管理弹层。绘制和命中都在窗口坐标中进行。
class WS_UI_API WSOverlay final
{
  public:
    using Result = std::function<void(int, const std::wstring&)>;
    static void Show(const std::shared_ptr<WSWidget>& anchor, std::vector<std::wstring> entries, Result result,
                     std::wstring title = {}, bool modal = false, int width = 0, NimRect anchorArea = {});
    static void Show(const std::shared_ptr<WSWidget>& anchor, std::vector<std::wstring> entries, Result result,
                     std::wstring title, bool modal, int width, NimRect anchorArea, int initial);
    static void ShowColors(const std::shared_ptr<WSWidget>& anchor, NimRect cell, const std::wstring& value,
                           bool list, int index, const std::vector<std::wstring>& choices, Result result);
    static void Dismiss(uintptr_t window);
    static bool Active(uintptr_t window);
    static bool EditingColor(uintptr_t window);
    static bool Route(uintptr_t window, const WSInput& e);
    static void Paint(uintptr_t window, NimCanvas& canvas, NimRect client);
    static void Destroy(uintptr_t window);

  private:
    struct Panel
    {
        std::weak_ptr<WSWidget> anchor;
        std::vector<std::wstring> entries;
        Result result;
        std::shared_ptr<WSColorPanel> colors;
        std::wstring title;
        bool modal = false;
        int width = 0, first = 0, selected = 0;
        NimRect area{}, rows{}, anchorArea{};
    };
    static std::map<uintptr_t, Panel>& Panels();
    static void Finish(uintptr_t window, int index);
};

class WS_UI_API WSInspector final
{
  public:
    struct Entry
    {
        std::weak_ptr<WSWidget> item;
        NimRect rect;
        std::wstring name;
        double micros = 0;
        int depth = 0;
    };
    static void Begin(uintptr_t window, NimRect region);
    static void End(uintptr_t window, NimCanvas& p, NimRect client);
    static bool Toggle(uintptr_t window);
    static bool Enabled(uintptr_t window);
    static void Record(WSWidget& widget, double elapsed);
    static void Event(WSWidget& widget, const WSChange& change);
    static bool Route(uintptr_t window, const WSInput& e);
    static void Destroy(uintptr_t window);
    static std::vector<Entry> Snapshot(uintptr_t window);
    static bool Edit(uintptr_t window, const std::wstring& key, const std::wstring& value);

  private:
    struct Frame
    {
        std::vector<Entry> entries;
        std::weak_ptr<WSWidget> selected;
        std::wstring last;
        NimRect panel{}, region{};
        WSWidget::WSClock::time_point start{}, previous{};
        double fps = 0, ms = 0;
        int first = 0;
        bool accessibility = false;
    };
    static std::map<uintptr_t, Frame>& Frames();
};
