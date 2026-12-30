#pragma once
#include "duilib/Widgets/WSControls.h"

// 设计器和正式浏览器共用属性定义，预览布局时无需启动浏览器进程。
class WSBrowserMetadata final
{
  public:
    static WSControlInfo Describe()
    {
        WSControlInfo info;
        info.label = L"浏览器";
        info.category = L"Browser";
        info.width = 720;
        info.height = 480;
        info.fields = L"url,browsermode,zoomfactor,framerate";
        info.initial = {{L"url", L"about:blank"},
                        {L"browsermode", L"offscreen"},
                        {L"zoomfactor", L"1"},
                        {L"framerate", L"30"}};
        info.events = {L"created", L"address", L"title",    L"loading", L"loaded",
                       L"error",   L"message", L"download", L"popup"};
        return info;
    }
};
