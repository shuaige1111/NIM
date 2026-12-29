#pragma once
#include "duilib/Portable/Canvas.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string_view>
#include <vector>

#if defined(_WIN32) && defined(UILIB_EXPORTS)
#define WS_UI_API __declspec(dllexport)
#elif defined(_WIN32)
#define WS_UI_API __declspec(dllimport)
#else
#define WS_UI_API
#endif

class WSConnection;
class WSWidget;
struct WSEvent;
struct WSLayoutItem;
class WSCommand;

struct WSTheme
{
    uint32_t panel = 0xfff9fbfc, surface = 0xffffffff, line = 0xffced9df;
    uint32_t ink = 0xff1b333f, muted = 0xff576f79, accent = 0xff087d85;
    uint32_t tint = 0xffd8f0ef, error = 0xffba3444, warning = 0xff996015;
    int row = 30, font = 13, gap = 6;
    int radius = 6, animation = 150;
};

struct WSInput
{
    enum class Type
    {
        Press,
        Double,
        Context,
        Move,
        Release,
        Wheel,
        Key,
        Cancel,
        Blur,
        Leave,
        Drop,
        MiddlePress,
        RightPress
    };
    enum class Key
    {
        None,
        Left,
        Right,
        Up,
        Down,
        Home,
        End,
        Enter,
        Escape,
        Back,
        Delete,
        Space,
        SelectAll,
        Copy,
        Paste,
        Undo,
        Redo,
        Cut
    };
    Type type;
    int x = 0, y = 0, delta = 0;
    Key key = Key::None;
    std::wstring text;
    bool shift = false, ctrl = false;
    bool Click() const
    {
        return type == Type::Press || type == Type::Double;
    }
};

struct WSChange
{
    std::wstring action;
    int index = -1, column = -1;
    std::wstring value;
    double lower = 0, upper = 0;
};

class WS_UI_API WSWidget : public std::enable_shared_from_this<WSWidget>
{
    friend class WSAccessibleAdapter;

  public:
    using WSProps = std::map<std::wstring, std::wstring>;
    using WSClock = std::chrono::steady_clock;
    virtual ~WSWidget() = default;
    static std::shared_ptr<WSWidget> Create(const std::wstring& tag);
    static const std::vector<std::wstring>& Tags();
    void Configure(WSProps properties);
    // 宿主同步影响原生布局的属性。连接随宿主释放，控件可以在页面销毁后继续被应用持有。
    using HostProperty = std::function<void(const std::wstring&, const std::wstring&)>;
    WSConnection BindHostProperties(HostProperty sync);
    void Set(const std::wstring& key, const std::wstring& value);
    std::wstring Get(const std::wstring& key, const std::wstring& fallback = {}) const;
    const WSProps& Properties() const
    {
        return props_;
    }
    virtual NimRect Measure(NimRect available) const;
    virtual void Arrange(NimRect bounds, size_t children);
    bool TabStop() const;
    void SetEventParent(const std::shared_ptr<WSWidget>& parent);
    std::shared_ptr<WSWidget> EventParent() const;
    using EventHandler = std::function<void(WSEvent&)>;
    WSConnection OnEvent(const std::wstring& action, EventHandler handler, bool capture = false);
    static std::shared_ptr<WSWidget> Focused(uintptr_t window);
    static void ClearFocus(uintptr_t window);
    void SetFocused(bool focused);
    virtual NimRect Slot(size_t) const
    {
        return bounds_;
    }
    void Paint(NimCanvas& canvas, bool hot, bool focused, bool enabled);
    bool Input(WSInput event);
    virtual bool Tick(WSClock::time_point)
    {
        return false;
    }
    virtual bool Animated() const
    {
        return false;
    }
    virtual bool AcceptsText() const
    {
        return false;
    }
    bool AcceptsFiles() const
    {
        return tag == L"WSFileDrop" || Flag(L"acceptfiles");
    }
    virtual bool CanPaste() const
    {
        return AcceptsText();
    }
    using WSListener = std::function<void(const WSChange&)>;
    WSConnection Subscribe(WSListener listener);
    void BindCommand(const std::shared_ptr<WSCommand>& command);
    std::shared_ptr<WSCommand> Command() const
    {
        return command_;
    }
    NimRect InputCaret() const
    {
        return inputCaret_;
    }
    NimRect Bounds() const
    {
        return bounds_;
    }
    void Refresh();
    void InvalidatePaint(NimRect rect);
    void InvalidateArrange();
    void InvalidateMeasure();
    std::function<void(NimRect)> repaint;
    std::function<void()> arrange;
    std::function<void()> measure;
    std::function<void(const WSChange&)> changed;
    std::function<void()> invalidate;
    std::function<void(const std::wstring&)> copy;
    std::wstring tag;
    WSTheme theme;
    std::vector<std::wstring> items;
    int selected = 0;
    std::wstring text;
    uintptr_t window = 0;
    double scale = 1;

  protected:
    explicit WSWidget(std::wstring type) : tag(std::move(type))
    {
    }
    using WSType = WSInput::Type;
    using WSKey = WSInput::Key;
    virtual void Load()
    {
    }
    virtual bool UpdateProperty(const std::wstring&, const std::wstring&)
    {
        return false;
    }
    void Publish(const WSChange& change);
    size_t PendingCount() const
    {
        return pending_.size();
    }
    void DiscardPending(size_t count)
    {
        pending_.resize(count);
    }
    virtual void Draw(NimCanvas& canvas) = 0;
    virtual bool Handle(const WSInput&)
    {
        return false;
    }
    double Number(const std::wstring& key, double fallback = 0) const;
    int Integer(const std::wstring& key, int fallback = 0) const;
    bool Flag(const std::wstring& key, bool fallback = false) const;
    static std::vector<std::wstring> Split(const std::wstring& s, wchar_t separator = L'|');
    static double Parse(const std::wstring& s, double fallback);
    static std::wstring Format(double value, int precision = 2);
    static uint32_t Color(const std::wstring& s, uint32_t fallback);
    static uint32_t Mix(uint32_t a, uint32_t b, double t);
    void Emit(const std::wstring& action, int index = -1, const std::wstring& value = {}, int column = -1,
              double low = 0, double high = 0);
    void Label(NimCanvas& p, NimRect r, const std::wstring& s, uint32_t ink = 0, int align = 0,
               bool bold = false) const;
    void Button(NimCanvas& p, NimRect r, const std::wstring& s, bool active = false) const;
    void CheckMark(NimCanvas& p, int x, int y, uint32_t color) const;
    void CheckBox(NimCanvas& p, NimRect area, bool checked, bool hover) const;
    void Dot(NimCanvas& p, int x, int y, int radius, uint32_t color) const;
    void Rule(NimCanvas& p, NimRect r, double fraction, uint32_t color) const;
    NimRect bounds_, inputCaret_;
    NimRect contentSize_{};
    int mouseX_ = -1, mouseY_ = -1;
    size_t childCount_ = 0;
    bool hot_ = false, focused_ = false, enabled_ = true;
    WSProps props_;

  private:
    friend struct WSLayoutItem;
    friend class WSThemeManager;
    struct RouteEntry
    {
        std::wstring action;
        EventHandler handler;
        bool capture;
    };
    std::weak_ptr<WSWidget> parent_;
    std::map<size_t, RouteEntry> routes_;
    bool HasRoutes() const;
    bool Route(WSEvent& event, const std::function<void()>& target);
    void Dispatch(WSEvent& event, bool capture);
    bool HandleInput(const WSInput& event);
    std::weak_ptr<HostProperty> hostProperty_;
    bool tracked_ = false;
    size_t serial_ = 0;
    std::map<size_t, WSListener> listeners_;
    std::shared_ptr<WSCommand> command_;
    void Appearance();
    std::vector<WSChange> pending_;
};
