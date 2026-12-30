#pragma once
#include "WSDesktop.h"

class WSDesktopPlatform final
{
  public:
    static NimRect Client(uintptr_t window)
    {
        auto owner = WSWindow::FromHandle(window);
        return owner ? owner->ClientPixels() : NimRect{};
    }
    static bool Notify(WSWindow& window, const std::wstring& title, const std::wstring& text,
                       WSMessageKind kind);
};
