#pragma once
#include "duilib/Widgets/WSApplication.h"

class WSMonitors final
{
  public:
    static std::vector<WSScreen> Query(int screen);
    static WSScreen Select(const std::vector<WSScreen>& displays, NimRect window, WSScreen fallback);
};
