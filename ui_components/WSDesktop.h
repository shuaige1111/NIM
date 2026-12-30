#pragma once
#include "duilib/Widgets/WSControls.h"
#include "duilib/Platform/WSFileDialog.h"

#if defined(_WIN32) && defined(NimComponents_EXPORTS)
#define WS_DESKTOP_API __declspec(dllexport)
#elif defined(_WIN32)
#define WS_DESKTOP_API __declspec(dllimport)
#else
#define WS_DESKTOP_API
#endif

// 只管理显式登记的窗口。应用仍然拥有主窗口和它打开的子窗口。
class WS_DESKTOP_API WSWindowManager final
{
  public:
    static bool Register(const std::wstring& group, const std::wstring& id, WSWindow& window);
    static void Unregister(const std::wstring& group, const std::wstring& id);
    static WSWindow* Find(const std::wstring& group, const std::wstring& id);
    static std::vector<WSWindow*> All(const std::wstring& group = {});
    static WSWindow* ShowOnce(WSWindow& parent, const std::wstring& group, const std::wstring& id,
                              const std::wstring& layout, const std::wstring& title,
                              WSWindow::Ready ready = {});
    static void CloseAll(const std::wstring& group = {});
    static void AllowRegistration(bool allow);
};

enum class WSMessageKind
{
    Info,
    Warning,
    Error,
    Question
};

struct WSMessageOptions
{
    std::wstring title, content;
    WSMessageKind kind = WSMessageKind::Info;
    std::vector<std::wstring> buttons;
    int defaultButton = 0;
    int width = 440;
};

class WS_DESKTOP_API WSDialogs final
{
  public:
    using Result = std::function<void(int)>;
    using Translate = std::function<std::wstring(const std::wstring&)>;
    // 安装后，已有 XML 消息框和弹出菜单改用独立窗口。未安装时保留窗口内弹层。
    static void Install(Translate translate = {});
    static std::shared_ptr<WSWindow> Message(WSWindow& parent, WSMessageOptions options, Result done = {});
    static std::shared_ptr<WSWindow> Open(WSWindow& parent, const std::wstring& layout,
                                          const std::wstring& title, bool modal, WSWindow::Ready ready = {},
                                          Result done = {});
    static void Finish(WSWindow& window, int result);
    static void CancelAll();
    static bool Files(WSWindow& parent, WSFileDialog::WSRequest options,
                      std::function<void(WSFileDialog::State, std::vector<std::wstring>)> done);
};

struct WSMenuItem
{
    std::wstring id, text, icon, shortcut;
    bool checked = false, enabled = true, separator = false;
    std::vector<WSMenuItem> children;
};

class WS_DESKTOP_API WSMenu final
{
  public:
    using Result = std::function<void(const std::wstring&)>;
    // 锚点使用父窗口客户区的逻辑坐标，越界时向上或向左展开。
    static std::shared_ptr<WSWindow> Show(WSWindow& parent, NimRect anchor, std::vector<WSMenuItem> items,
                                          Result done = {}, int width = 246);
    static bool Load(const std::wstring& xml, std::vector<WSMenuItem>& items);
    static WSConnection Bind(WSWindow& parent, const std::vector<WSMenuItem>& items, Result command);
};

enum class WSToastPosition
{
    Top,
    Center,
    Bottom,
    BottomRight
};

class WS_DESKTOP_API WSNotification final
{
  public:
    struct Entry
    {
        std::wstring title, text;
        WSMessageKind kind;
        std::chrono::system_clock::time_point time;
    };
    static void Toast(WSWindow& owner, std::wstring text, int milliseconds = 3200,
                      WSToastPosition position = WSToastPosition::BottomRight, bool failed = false);
    static void Dismiss(WSWindow& owner, bool clearQueue = true);
    static bool Send(WSWindow& owner, const std::wstring& title, const std::wstring& text,
                     WSMessageKind kind = WSMessageKind::Info);
    static std::vector<Entry> History();
    static void Clear();
    static void ShowCenter(WSWindow& owner);
};

class WS_DESKTOP_API WSShadow final
{
  public:
    static bool Apply(WSWindow& window, bool enabled = true, int radius = 8);
};

class WS_DESKTOP_API WSTrayIcon final
{
  public:
    WSTrayIcon();
    ~WSTrayIcon();
    WSTrayIcon(const WSTrayIcon&) = delete;
    WSTrayIcon& operator=(const WSTrayIcon&) = delete;
    bool Show(WSWindow& window, const std::wstring& tooltip, std::vector<WSMenuItem> menu = {},
              WSMenu::Result chosen = {}, std::function<void()> activate = {});
    void Hide();
    bool Visible() const;
    void SetTooltip(const std::wstring& tooltip);

  private:
    class Impl;
    std::shared_ptr<Impl> impl_;
};
