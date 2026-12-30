#include "NimEmbeddedResources.h"
#include "WSGalleryData.h"
#include <duilib/Widgets/WSApplication.h>
#ifdef NIM_DESKTOP_COMPONENTS
#include "ui_components/WSDesktop.h"
#endif
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv)
{
#ifdef NIM_DESKTOP_COMPONENTS
    WSDialogs::Install();
#endif
    WSPluginManager::LoadConfigured(false);
    WSApplication app;
    WSWindow window(L"NIM UI · WSGallery");
    WSGalleryData controller;
    if (!app.Initialize(NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes),
                        NimEmbeddedResources::sha256) ||
        !window.Load(L"gallery.xml"))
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
                             controller.Bind(find);
                         });
    if (result)
    {
        std::cerr << app.LastError() << '\n';
    }
    return result;
}
