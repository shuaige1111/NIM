#include <ui_components/Browser/WSBrowser.h>
#include "NimEmbeddedResources.h"

class WSBrowserExample final
{
  public:
    static void Home(WSBrowser& web)
    {
        // 初始内容完全内嵌。只有这份页面能够调用下面登记的消息回调。
        web.LoadHTML(LR"html(<!doctype html><meta charset="utf-8"><style>
          body{font:16px system-ui;color:#1c3547;margin:10vh 10vw;background:#f5fafb}
          h1{font-size:38px;letter-spacing:-1px}p{line-height:1.7}
          small{color:#007d83;letter-spacing:3px}button,input{border:1px solid #bbd3da;
          padding:11px 16px;border-radius:8px;font:inherit}button{background:#007d83;color:white}
          output{display:block;padding-top:20px;color:#007d83}</style>
          <small>NIM / CEF</small><h1>在窗口中嵌入网页</h1>
          <p>输入一段文字，发送给 C++。收到的回复会显示在下方。</p>
          <input id="value" value="你好，NIM"><button onclick="nimPostMessage(document.querySelector('#value').value)">发送消息</button>
          <output></output><script>addEventListener('nimmessage',event=>{
          document.querySelector('output').textContent=event.detail})</script>)html");
    }
    static void Bind(WSWindow& ui)
    {
        auto web = ui.Find<WSBrowser>(L"web");
        auto address = ui.Find<WSClearEdit>(L"address");
        web->OnMessage({},
                       [weak = std::weak_ptr<WSBrowser>(web)](const auto& message)
                       {
                           if (auto current = weak.lock())
                           {
                               current->PostToPage(L"C++ 已收到  " + message);
                           }
                       });
        web->changed = [address](const WSChange& event)
        {
            if (event.action == L"address")
            {
                address->Set(L"text", event.value.find(L"data:") == 0 ? L"" : event.value);
            }
        };
        auto go = [web, address](const WSChange& event)
        {
            if (event.action == L"command" || event.action == L"commit")
            {
                auto url = address->text;
                if (url.rfind(L"https://", 0) == 0 || url.rfind(L"http://", 0) == 0)
                {
                    web->LoadURL(url);
                }
            }
        };
        ui.Find(L"go")->changed = go;
        address->changed = [weak = std::weak_ptr<WSBrowser>(web)](const WSChange& e)
        {
            if (auto current = weak.lock();
                current && e.action == L"commit" &&
                (e.value.rfind(L"https://", 0) == 0 || e.value.rfind(L"http://", 0) == 0))
            {
                current->LoadURL(e.value);
            }
        };
        ui.Find(L"back")->changed = [web](const WSChange&)
        {
            web->GoBack();
        };
        ui.Find(L"next")->changed = [web](const WSChange&)
        {
            web->GoForward();
        };
        ui.Find(L"refresh")->changed = [web](const WSChange&)
        {
            web->Reload();
        };
        ui.Find(L"home")->changed = [web](const WSChange&)
        {
            Home(*web);
        };
        ui.Find(L"tools")->changed = [web](const WSChange&)
        {
            web->DevTools(true);
        };
        Home(*web);
    }
};

int WSBrowserApplication::Run()
{
    WSApplication app;
    WSWindow window(L"NIM · 浏览器");
    if (!app.Initialize(NimEmbeddedResources::bytes, sizeof(NimEmbeddedResources::bytes),
                        NimEmbeddedResources::sha256) ||
        !window.Load(L"browser.xml"))
    {
        return 1;
    }
    return app.Run(window, WSBrowserExample::Bind);
}
