#pragma once
#include "duilib/UIlib.h"

// 在分发本窗口消息期间切换旧控件的比例，嵌套消息返回后恢复外层窗口的比例。
class WSDpiScope final
{
  public:
    explicit WSDpiScope(HWND window);
    ~WSDpiScope();
    static UINT Dpi(HWND window);
    static void Change(ui::Window& window, UINT dpi, const RECT* suggested);

  private:
    static void ScaleChild(ui::Control& control, int previous);
    UINT previous_;
};
