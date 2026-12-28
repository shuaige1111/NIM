#pragma once
#include "duilib/Portable/Canvas.h"

// 两种画布共用同一套窗口事件、坐标换算和提交时机。
class WSWindowSurface
{
  public:
    virtual ~WSWindowSurface() = default;
    virtual NimCanvas& Canvas() = 0;
    virtual void Resize(int width, int height) = 0;
    virtual void Present(NimRect region) = 0;
};
