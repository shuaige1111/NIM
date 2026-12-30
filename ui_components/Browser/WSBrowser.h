#pragma once
#include "duilib/Widgets/WSControls.h"

#if defined(_WIN32) && defined(NimCEF_EXPORTS)
#define WS_CEF_API __declspec(dllexport)
#elif defined(_WIN32)
#define WS_CEF_API __declspec(dllimport)
#else
#define WS_CEF_API
#endif

class WSBrowserApplication final
{
  public:
    static int Run();
};

class WSBrowserRuntime final
{
  public:
    // 在主程序入口调用。子进程直接把退出码交给系统，主进程只运行一次应用回调。
    static WS_CEF_API int Run(int argc, char** argv, const std::function<int()>& application,
                              void* sandbox = nullptr);
    static WS_CEF_API bool Active();
};

class WSBrowserState;
class WS_CEF_API WSBrowser final : public WSWidget
{
    friend class WSBrowserState;

  public:
    WSBrowser();
    ~WSBrowser() override;
    static bool Register();
    void LoadURL(const std::wstring& url);
    void LoadHTML(const std::wstring& html);
    std::wstring URL() const;
    bool Loading() const;
    bool CanGoBack() const;
    bool CanGoForward() const;
    void GoBack();
    void GoForward();
    void Reload();
    void Stop();
    void SetZoom(double factor);
    void Download(const std::wstring& url);
    void DevTools(bool show);
    void ExecuteJavaScript(const std::wstring& code);
    // JS 回调只接受主框架且要求精确匹配来源。空来源只允许由本控件 LoadHTML 的页面。
    void OnMessage(std::wstring origin, std::function<void(const std::wstring&)> handler);
    void PostToPage(const std::wstring& text);
    bool AcceptsText() const override;
    void Arrange(NimRect area, size_t children) override;

  private:
    void Load() override;
    void Draw(NimCanvas& canvas) override;
    bool Handle(const WSInput& input) override;
    bool UpdateProperty(const std::wstring& name, const std::wstring& value) override;
    std::shared_ptr<WSBrowserState> state_;
};
