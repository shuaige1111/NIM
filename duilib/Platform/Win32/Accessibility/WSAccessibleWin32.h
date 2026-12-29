#pragma once
#ifdef NIM_ENABLE_ACCESSIBILITY
#include "duilib/Accessibility/WSAccessibility.h"

class WSAccessibleWin32 final : public WSAccessibleProvider
{
  public:
    static LRESULT Object(ui::Window& window, WPARAM key, LPARAM data);
    static void Collect(ui::Window& window);
    void Notify(uintptr_t window, WSAccessibleEvent event, const WSAccessibleNode& before,
                const WSAccessibleNode& after) override;
    void Remove(uintptr_t window) override;

  private:
    static void Visit(ui::Window& window, ui::Control* child, uint64_t parent, bool enabled);
};
#endif
