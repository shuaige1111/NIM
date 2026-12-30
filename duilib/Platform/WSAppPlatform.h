#pragma once
#include "duilib/Widgets/WSApplication.h"

class WSNativeWindow
{
  public:
    virtual ~WSNativeWindow() = default;
    virtual void Show() = 0;
    virtual void Activate() = 0;
    virtual void SetVisible(bool visible) = 0;
    virtual void PlacePopup(int x, int y, bool passive) = 0;
    virtual void CloseWindow() = 0;
    virtual bool Alive() const = 0;
    virtual uintptr_t Handle() const = 0;
    virtual WSScreen Screen() const = 0;
    virtual NimRect ClientPixels() const = 0;
    virtual std::shared_ptr<WSWidget> Lookup(const std::wstring& name) = 0;
    virtual bool FocusWidget(const std::wstring& name) = 0;
    std::function<void()> closed;
};

class WSAppPlatform
{
  public:
    virtual ~WSAppPlatform() = default;
    static std::unique_ptr<WSAppPlatform> Create();
    virtual void Run(const WSResourceManager& resources, std::function<void()> start,
                     std::function<void()> finish) = 0;
    virtual std::unique_ptr<WSNativeWindow> MakeWindow(const std::wstring& layout, const std::wstring& title,
                                                       WSNativeWindow* owner, bool modal) = 0;
    virtual bool Schedule(std::chrono::milliseconds delay, WSDispatcher::Task work) = 0;
    virtual std::vector<unsigned char> ReadResource(const std::wstring& path) const = 0;
    virtual void Stop() = 0;
};
