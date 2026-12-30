#include "NimEmbeddedResources.h"
#include "WSDesigner.h"
#include <duilib/Widgets/WSApplication.h>
#include <iostream>
#include <stdexcept>
#include "ui_components/Browser/WSBrowserMetadata.h"

class WSBrowserPreview final : public WSWidget
{
  public:
    WSBrowserPreview() : WSWidget(L"WSBrowser")
    {
    }

  private:
    void Draw(NimCanvas& canvas) override
    {
        auto r = Bounds();
        canvas.Fill(r, theme.surface);
        canvas.Stroke(r, theme.line);
        WSPainter::Icon(canvas, {r.x + r.w / 2 - 16, r.y + r.h / 2 - 45, 32, 32}, L"globe", theme.accent);
        canvas.Text({r.x + 8, r.y + r.h / 2 - 6, r.w - 16, 26},
                    L"WSBrowser  ·  " + Get(L"browsermode", L"offscreen"), theme.ink, theme.font, 1, true);
        canvas.Text({r.x + 8, r.y + r.h / 2 + 22, r.w - 16, 24}, Get(L"url", L"about:blank"), theme.muted,
                    theme.font, 1);
    }
};

int main(int argc, char** argv)
{
    WSRegistry::Register<WSBrowserPreview>(L"WSBrowser", WSBrowserMetadata::Describe());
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
