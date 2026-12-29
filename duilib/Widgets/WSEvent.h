#pragma once
#include "WSFoundation.h"

// 路由事件只在当前回调内有效。需要稍后处理时复制输入或变化值。
struct WSEvent
{
    enum class Phase
    {
        Capture,
        Target,
        Bubble
    };
    const std::wstring& action;
    WSWidget& source;
    const WSInput* input = nullptr;
    const WSChange* change = nullptr;
    WSWidget* current = nullptr;
    Phase phase = Phase::Target;
    bool handled = false;
    bool stopped = false;
    bool prevented = false;

    void StopPropagation()
    {
        stopped = true;
    }
    void PreventDefault()
    {
        prevented = true;
        handled = true;
    }
};
