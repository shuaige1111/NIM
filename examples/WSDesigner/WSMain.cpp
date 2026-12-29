#include "NimEmbeddedResources.h"
#include "WSDesigner.h"
#include <duilib/Widgets/WSApplication.h>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv)
{
    WSPluginManager::LoadConfigured(true);
    WSApplication app;
    WSWindow window(L"NIM UI · WSDesigner");
    WSDesigner controller;
    if (!app.Initialize(NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes),
                        NimEmbeddedResources::sha256) ||
        !window.Load(L"designer.xml"))
    {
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
                             controller.focus = [&ui](const std::wstring& name)
                             {
                                 ui.Focus(name);
                             };
                             controller.Bind(find);
                             auto args = WSApplication::Arguments(argc, argv);
                             if (args.size() == 2)
                             {
                                 controller.OpenFile(args[1]);
                             }
                         });
    if (result)
    {
        std::cerr << app.LastError() << '\n';
    }
    return result;
}
