#pragma once
#include "WSAccessibility.h"

// 适配器只在宿主 UI 线程访问控件，不把平台的 COM 或总线类型带入控件头文件。
class WSAccessibleAdapter final
{
  public:
    static WSAccessibleNode Describe(WSWidget& widget);
    static WSAccessibleNode Virtual(WSWidget& widget, const WSAccessibleNode& parent, uint32_t part,
                                    double scale, NimRect origin);
    static uint32_t ChildCount(const WSAccessibleNode& node);
    static std::vector<NimRect> TextBounds(WSWidget& widget, int first, int last);
    static int TextOffset(WSWidget& widget, int x, int y);
    static uint32_t Hit(WSWidget& widget, int x, int y);
    static bool Apply(WSWidget& widget, const WSAccessibleNode& node, WSAccessibleAction action,
                      const std::wstring& argument, int first, int last);
    static NimRect Screen(NimRect rect, double scale, NimRect origin);
};
