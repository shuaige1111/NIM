#include <duilib/Widgets/WSControls.h>
#include "NimEmbeddedResources.h"
#include <iostream>

// 该类型只在本示例注册，控件库无需包含应用代码。
class WSExampleReading final : public WSWidget
{
  public:
    WSExampleReading() : WSWidget(L"WSExampleReading")
    {
    }
    static WSControlInfo Metadata()
    {
        WSControlInfo info;
        info.label = L"读数";
        info.fields = L"text";
        info.tabStop = false;
        info.height = 40;
        return info;
    }

  private:
    void Draw(NimCanvas& canvas) override
    {
        canvas.Text(Bounds(), text, theme.ink, theme.font, 1, true);
    }
};

int main(int argc, char** argv)
{
    WSApplication app;
    if (!app.Initialize(NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes),
                        NimEmbeddedResources::sha256))
    {
        std::cerr << app.LastError() << '\n';
        return 1;
    }
    if (!WSRegistry::Register<WSExampleReading>(L"WSExampleReading", WSExampleReading::Metadata()))
    {
        return 1;
    }
    // 只从用户显式允许的清单中加载。窗口 XML 不能指定动态库路径。
    auto args = WSApplication::Arguments(argc, argv);
    if (args.size() != 2)
    {
        std::cerr << "Usage: NimPluginHost /absolute/path/to/plugin.json\n";
        return 2;
    }
    auto manifest = std::filesystem::path(args[1]);
    auto info = WSPluginManager::Inspect(manifest);
    if (info.id != "com.example.instruments" || !WSPluginManager::Trust(manifest))
    {
        std::cerr << "Cannot authorize instrument plugin. " << info.diagnostic << '\n';
        return 2;
    }
    auto plugin = WSPluginManager::Load(manifest);
    if (!plugin.loaded)
    {
        std::cerr << plugin.diagnostic << '\n';
        return 2;
    }
    WSWindow window(L"NIM · Plugin");
    window.Load(L"host.xml");
    WSConnection commit;
    return app.Run(window,
                   [&](WSWindow& ui)
                   {
                       auto meter = ui.Find(L"meter");
                       auto output = ui.Find<WSExampleReading>(L"reading");
                       if (!meter || !output)
                       {
                           app.Quit(1);
                           return;
                       }
                       commit =
                           meter->OnEvent(L"commit",
                                          [output](WSEvent& event)
                                          {
                                              if (event.change)
                                              {
                                                  output->Set(L"text", L"负载  " + event.change->value + L"%");
                                              }
                                          });
                   });
}
