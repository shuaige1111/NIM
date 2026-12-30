#pragma once
#include "WSFoundation.h"
#include "core/NimVersion.h"
#include <array>

struct WS_UI_API WSScreen
{
    NimRect pixels{};
    double scale = 1;
    int Logical(int pixel) const;
    int Pixel(int logical) const;
    NimRect ToPixels(NimRect logical) const;
};

// 资源由程序内嵌，注册后由库保管副本，所有窗口共用。
class WS_UI_API WSResourceManager final
{
  public:
    WSResourceManager();
    ~WSResourceManager();
    WSResourceManager(const WSResourceManager&) = delete;
    WSResourceManager& operator=(const WSResourceManager&) = delete;
    bool Load(const unsigned char* data, size_t size, const std::array<unsigned char, 32>& digest);
    const unsigned char* Data() const;
    size_t Size() const;
    const std::array<unsigned char, 32>& Digest() const;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

class WS_UI_API WSDispatcher final
{
  public:
    using Task = std::function<void()>;
    bool Post(Task task) const;
    bool After(std::chrono::milliseconds delay, Task task) const;
    bool IsUiThread() const;
    WSConnection Repeat(std::chrono::milliseconds interval, Task task) const;

  private:
    friend class WSApplication;
    class Impl;
    std::shared_ptr<Impl> impl_;
};

class WS_UI_API WSTimer final
{
  public:
    bool Start(const WSDispatcher& dispatcher, std::chrono::milliseconds interval, WSDispatcher::Task task);
    void Stop();

  private:
    WSConnection timer_;
};

class WS_UI_API WSWindow final
{
  public:
    using Ready = std::function<void(WSWindow&)>;
    explicit WSWindow(std::wstring title = {});
    ~WSWindow();
    WSWindow(const WSWindow&) = delete;
    WSWindow& operator=(const WSWindow&) = delete;
    bool Load(const std::wstring& layout);
    std::shared_ptr<WSWidget> Find(const std::wstring& name) const;
    template <class T> std::shared_ptr<T> Find(const std::wstring& name) const
    {
        return std::dynamic_pointer_cast<T>(Find(name));
    }
    bool Focus(const std::wstring& name);
    // 注册关闭回调。窗口与子控件释放后只通知一次。
    void OnClosed(std::function<void()> callback);
    static WSWindow* FromHandle(uintptr_t handle);
    void Activate();
    void SetVisible(bool visible);
    // 在就绪回调中指定弹出窗口的屏幕像素位置。提示窗口可以保留原来的焦点。
    void PlacePopup(int x, int y, bool passive = false);
    void Close();
    bool IsOpen() const;
    WSScreen Screen() const;
    // 客户区左上角和大小都使用屏幕物理像素。
    NimRect ClientPixels() const;
    uintptr_t Handle() const;
    // 子窗口由应用持有，关闭后继续持有的句柄会变成无效窗口。
    std::shared_ptr<WSWindow> Open(const std::wstring& layout, const std::wstring& title, Ready ready = {},
                                   bool modal = false);
    WSDispatcher Dispatcher() const;
    bool Post(Ready task);

  private:
    friend class WSApplication;
    class Impl;
    std::shared_ptr<Impl> impl_;
};

class WS_UI_API WSApplication final
{
  public:
    static const char* IncompatibleModule(unsigned abi = NIM_ABI_VERSION,
                                          unsigned minor = NIM_VERSION_MINOR) noexcept;
    WSApplication();
    ~WSApplication();
    WSApplication(const WSApplication&) = delete;
    WSApplication& operator=(const WSApplication&) = delete;
    bool Initialize(const unsigned char* data, size_t size, const std::array<unsigned char, 32>& digest,
                    unsigned abi = NIM_ABI_VERSION, unsigned minor = NIM_VERSION_MINOR);
    int Run(WSWindow& window, WSWindow::Ready ready = {});
    WSDispatcher Dispatcher() const;
    void Quit(int result = 0);
    std::string LastError() const;
    // 仅在 UI 线程、应用运行期间读取，路径从资源根目录开始。
    std::vector<unsigned char> ReadResource(const std::wstring& path) const;
    static std::vector<std::wstring> Arguments(int argc, char** argv);

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};
