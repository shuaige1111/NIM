#pragma once
#include "WSWidget.h"
#include <variant>

enum class WSThemeType
{
    FluentLight,
    FluentDark,
    Office,
    IDE,
    Minimal
};

enum class WSDensity
{
    Compact,
    Normal,
    Comfortable
};

class WS_UI_API WSThemeManager final
{
  public:
    static void SetTheme(WSThemeType theme);
    static void SetDensity(WSDensity density);
    static void SetAccentColor(uint32_t color);
    static WSTheme Current();
    static WSTheme Palette(WSThemeType theme, WSDensity density);
    static WSThemeType Mode();

  private:
    friend class WSWidget;
    static void Track(const std::weak_ptr<WSWidget>& item);
    static void Update();
};

class WS_UI_API WSAnimation final
{
  public:
    enum class Ease
    {
        Linear,
        OutCubic,
        InOut
    };
    void Start(double from, double to, int duration, Ease ease = Ease::OutCubic);
    double Value(WSWidget::WSClock::time_point now = WSWidget::WSClock::now()) const;
    bool Active() const;

  private:
    WSWidget::WSClock::time_point start_{};
    double from_ = 0, to_ = 0;
    int duration_ = 0;
    Ease easing_ = Ease::Linear;
};

class WS_UI_API WSCommand final
{
  public:
    explicit WSCommand(std::function<void()> execute);
    bool Execute();
    void Enable(bool enabled);
    void Check(bool checked);
    bool Enabled() const
    {
        return enabled_;
    }
    bool Checked() const
    {
        return checked_;
    }
    void Attach(const std::shared_ptr<WSWidget>& widget);

  private:
    void Sync();
    std::function<void()> execute_;
    bool enabled_ = true, checked_ = false;
    std::vector<std::weak_ptr<WSWidget>> clients_;
};

class WS_UI_API WSShortcutManager final
{
  public:
    static bool Bind(const std::wstring& key, const std::shared_ptr<WSCommand>& command, uintptr_t window = 0);
    static bool Invoke(const std::wstring& key, uintptr_t window = 0);
    static void Remove(const std::wstring& key, uintptr_t window = 0);
    static void ClearWindow(uintptr_t window);
    static bool Occupied(const std::wstring& key, uintptr_t window = 0);

  private:
    static std::wstring Normalize(const std::wstring& key);
};

class WS_UI_API WSProperty final
{
  public:
    using Value = std::variant<bool, int, double, std::wstring>;
    static bool Apply(WSWidget& target, const std::wstring& name, const Value& value);
    static Value Read(const WSWidget& target, const std::wstring& name, const Value& fallback);
};

class WS_UI_API WSConnection final
{
  public:
    WSConnection() = default;
    explicit WSConnection(std::function<void()> disconnect) : disconnect_(std::move(disconnect))
    {
    }
    WSConnection(const WSConnection&) = delete;
    WSConnection& operator=(const WSConnection&) = delete;
    WSConnection(WSConnection&& other) noexcept
    {
        disconnect_.swap(other.disconnect_);
    }
    WSConnection& operator=(WSConnection&& other) noexcept
    {
        if (this != &other)
        {
            Disconnect();
            disconnect_.swap(other.disconnect_);
        }
        return *this;
    }
    ~WSConnection()
    {
        Disconnect();
    }
    bool Connected() const
    {
        return static_cast<bool>(disconnect_);
    }
    void Disconnect()
    {
        std::function<void()> fn;
        fn.swap(disconnect_);
        if (fn)
        {
            fn();
        }
    }

  private:
    std::function<void()> disconnect_;
};
