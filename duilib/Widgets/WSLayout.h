#pragma once
#include "WSWidget.h"

// 布局项不持有控件，宿主可以用相同接口提交原生子项的测量结果。
struct WS_UI_API WSLayoutItem
{
    NimRect preferred{0, 0, 120, 36};
    int minWidth = 0, minHeight = 0;
    int maxWidth = 32767, maxHeight = 32767;
    int columnSpan = 1, rowSpan = 1;
    int before = 0, after = 0;
    bool visible = true;
    std::wstring alignX, alignY, anchors;
    static WSLayoutItem From(const WSWidget& child, NimRect available);
    NimRect Fit(NimRect allocation) const;
    bool operator==(const WSLayoutItem& other) const;
};

class WS_UI_API WSLayout final
{
  public:
    static bool Automatic(const std::wstring& mode);
    static bool Tracks(const std::wstring& text);
    static std::vector<int> Distribute(const std::vector<int>& tracks, const std::vector<int>& minimum,
                                       const std::vector<int>& maximum, int available);
};
