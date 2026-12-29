#include "NimEmbeddedResources.h"
#include "WSExample.h"
#include <duilib/Widgets/WSApplication.h>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv)
{
    WSApplication app;
    WSWindow window(L"NIM SDK");
    WSExample controller;
    if (!app.Initialize(NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes),
                        NimEmbeddedResources::sha256) ||
        !window.Load(L"layout.xml"))
    {
        std::cerr << app.LastError() << '\n';
        return 1;
    }
    // 窗口创建后绑定控件，两端使用相同的生命周期。
    int result = app.Run(window,
                         [&](WSWindow& ui)
                         {
                             auto find = [&ui](const std::wstring& name)
                             {
                                 return ui.Find(name);
                             };
                             if (!controller.Bind(find))
                             {
                                 throw std::runtime_error("Missing SDK example controls");
                             }
                         });
    if (result)
    {
        std::cerr << app.LastError() << '\n';
    }
    return result;
}
