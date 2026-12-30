#include <ui_components/WSDesktop.h>
#include "NimEmbeddedResources.h"

class WSDesktopExample final
{
  public:
    WSTrayIcon tray;
    WSConnection shortcuts;
    std::vector<WSMenuItem> menu;
    std::wstring status = L"使用 Ctrl+N 打开窗口，Ctrl+S 另存为。";

    void Bind(WSWindow& ui)
    {
        WSWindowManager::Register(L"app", L"main", ui);
        WSShadow::Apply(ui);
        ui.Find<WSRenderView>(L"status")->render = [this](NimCanvas& p, NimRect r)
        {
            auto theme = WSThemeManager::Current();
            p.Text(r.Inset(10, 0), status, theme.muted, theme.font);
        };
        WSMenu::Load(LR"(<Menu>
            <Item text="文档" icon="file">
                <Item id="single" text="新建窗口" shortcut="Ctrl+N"/>
                <Item id="save" text="另存为" shortcut="Ctrl+S"/>
            </Item>
            <Separator/>
            <Item id="notify" text="桌面通知" icon="bell"/>
            <Item id="check" text="显示状态" checked="true"/>
            <Item id="quit" text="退出" icon="log-out"/>
        </Menu>)",
                     menu);
        auto command = [this, &ui](const std::wstring& id)
        {
            if (id == L"single")
            {
                WSWindowManager::ShowOnce(ui, L"notes", L"main", L"dialog.xml", L"备注",
                                          [](WSWindow& editor)
                                          {
                                              for (auto name : {L"cancel", L"accept"})
                                              {
                                                  editor.Find(name)->changed = [&editor](const WSChange&)
                                                  {
                                                      editor.Close();
                                                  };
                                              }
                                          });
            }
            else if (id == L"save")
            {
                WSFileDialog::WSRequest request;
                request.save = true;
                request.extensions = {L".xml"};
                request.title = L"另存为";
                request.fileName = L"example.xml";
                WSDialogs::Files(ui, request,
                                 [this, &ui](auto result, auto paths)
                                 {
                                     if (result == WSFileDialog::State::Selected)
                                     {
                                         Status(ui, L"目标路径  " + paths.front());
                                     }
                                 });
            }
            else if (id == L"check")
            {
                menu[3].checked = !menu[3].checked;
                ui.Find(L"status")->Set(L"visible", menu[3].checked ? L"true" : L"false");
            }
            else if (id == L"notify")
            {
                WSNotification::Send(ui, L"NIM", L"可以在通知中心查看历史消息。");
            }
            else if (id == L"quit")
            {
                ui.Close();
            }
        };
        shortcuts = WSMenu::Bind(ui, menu, command);
        for (auto name : {L"single", L"notify"})
        {
            ui.Find(name)->changed = [command, name](const WSChange&)
            {
                command(name);
            };
        }
        ui.Find(L"menu")->changed = [this, &ui, command](const WSChange&)
        {
            WSMenu::Show(ui, ui.Find(L"menu")->Bounds(), menu, command);
        };
        ui.Find(L"toast")->changed = [&ui](const WSChange&)
        {
            WSNotification::Toast(ui, L"设置已保存", 1800, WSToastPosition::Top);
        };
        ui.Find(L"center")->changed = [&ui](const WSChange&)
        {
            WSNotification::ShowCenter(ui);
        };
        ui.Find(L"tray")->changed = [this, &ui, command](const WSChange&)
        {
            if (tray.Visible())
            {
                tray.Hide();
                Status(ui, L"托盘图标已隐藏");
            }
            else
            {
                Status(ui,
                       tray.Show(ui, L"NIM", menu, command) ? L"托盘图标已显示" : L"当前桌面未提供托盘服务");
            }
        };
        ui.Find(L"files")->changed = [this, &ui](const WSChange& event)
        {
            if (event.action == L"pick")
            {
                Status(ui,
                       L"已选 " + std::to_wstring(ui.Find<WSFilePicker>(L"files")->paths.size()) + L" 个文件");
            }
        };
        for (auto name : {L"message", L"dialog"})
        {
            ui.Find(name)->changed = [this, &ui](const WSChange& event)
            {
                Status(ui, event.index == 0 ? L"操作已确认" : L"操作已取消");
            };
        }
    }
    void Status(WSWindow& ui, const std::wstring& value)
    {
        status = value;
        ui.Find(L"status")->Refresh();
    }
};

int main()
{
    WSApplication app;
    WSWindow mainWindow(L"NIM · 桌面组件");
    WSDesktopExample example;
    WSDialogs::Install(
        [](const std::wstring& id)
        {
            return id == L"confirm" ? L"确认操作" : id;
        });
    if (!app.Initialize(NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes),
                        NimEmbeddedResources::sha256) ||
        !mainWindow.Load(L"components.xml"))
    {
        return 1;
    }
    return app.Run(mainWindow,
                   [&](WSWindow& ui)
                   {
                       example.Bind(ui);
                   });
}
