#pragma once
#include "duilib/Widgets/WSFoundation.h"

enum class WSAccessibleRole
{
    Window,
    Group,
    Button,
    Switch,
    Slider,
    Spin,
    Text,
    Edit,
    Table,
    Tree,
    Cell,
    Chart,
    Progress,
    List,
    Tab,
    Item
};

enum class WSAccessibleAction
{
    Focus,
    Invoke,
    Toggle,
    SetValue,
    Increase,
    Decrease,
    Select,
    Expand,
    Collapse,
    ScrollIntoView,
    SetSelection
};

enum class WSAccessibleEvent
{
    Structure,
    Focus,
    Value,
    State,
    Selection,
    Text,
    Name,
    Bounds
};

struct WSAccessibleState
{
    bool enabled = true, focusable = false, focused = false, selected = false, checked = false;
    bool readOnly = false, expandable = false, expanded = false, offscreen = false, password = false,
         multiline = false;
};

// id 高位标识控件，低位为按需计算的子项序号。坐标使用屏幕物理像素。
struct WSAccessibleNode
{
    uint64_t id = 0, parent = 0;
    WSAccessibleRole role = WSAccessibleRole::Group;
    WSAccessibleState state;
    std::wstring name, description, value, unit, automationId;
    NimRect bounds{};
    double current = 0, minimum = 0, maximum = 100, step = 1;
    int row = -1, column = -1, rows = 0, columns = 0, depth = 0;
    size_t caret = 0, anchor = 0;
    uint64_t labelledBy = 0;
};

class WS_UI_API WSAccessibleProvider
{
  public:
    virtual ~WSAccessibleProvider() = default;
    virtual void Notify(uintptr_t window, WSAccessibleEvent event, const WSAccessibleNode& before,
                        const WSAccessibleNode& after) = 0;
    virtual void Remove(uintptr_t window) = 0;
};

class WS_UI_API WSAccessibilityTree final
{
  public:
    static constexpr uint64_t Root = uint64_t(1) << 32;
    explicit WSAccessibilityTree(uintptr_t window);
    ~WSAccessibilityTree();
    WSAccessibilityTree(const WSAccessibilityTree&) = delete;
    WSAccessibilityTree& operator=(const WSAccessibilityTree&) = delete;
    WSAccessibleNode Node(uint64_t id) const;
    size_t Count(uint64_t parent) const;
    uint64_t Child(uint64_t parent, size_t index) const;
    int Index(uint64_t id) const;
    std::vector<NimRect> TextBounds(uint64_t id, int first, int last) const;
    int TextOffset(uint64_t id, int x, int y) const;
    std::pair<int, int> VisibleText(uint64_t id) const;
    uint64_t Hit(int x, int y) const;
    uint64_t Focused() const;
    uint64_t Find(const WSWidget& widget) const;
    std::vector<WSAccessibleNode> Snapshot() const;
    bool Perform(uint64_t id, WSAccessibleAction action, const std::wstring& argument = {}, int first = 0,
                 int last = 0);
    uintptr_t Window() const;
    std::shared_ptr<WSWidget> Widget(uint64_t id) const;

  private:
    friend class WSAccessibility;
    class Impl;
    std::unique_ptr<Impl> impl_;
};

class WS_UI_API WSAccessibility final
{
  public:
    static bool Enabled();
    static std::shared_ptr<WSAccessibilityTree> Tree(uintptr_t window);
    static std::vector<uintptr_t> Windows();
    static void Destroy(uintptr_t window);
    static void Begin(uintptr_t window, NimRect bounds, const std::wstring& title, double scale,
                      WSAccessibleProvider* provider);
    static uint64_t Add(uintptr_t window, const std::shared_ptr<WSWidget>& widget, uint64_t parent,
                        std::function<void()> focus, bool enabled = true);
    static uint64_t Native(uintptr_t window, uintptr_t key, WSAccessibleNode node,
                           std::function<bool(WSAccessibleAction, const std::wstring&)> apply = {});
    static void Label(uintptr_t window, const std::wstring& name, const std::wstring& value);
    static void End(uintptr_t window);
    static WSAccessibleRole Role(const std::wstring& token, WSAccessibleRole fallback);
    static const wchar_t* RoleName(WSAccessibleRole role);
    static bool Hidden(const WSWidget& widget);
};
