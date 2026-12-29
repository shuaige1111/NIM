#pragma once
#include "Grid.h"
#include "duilib/Widgets/WSFoundation.h"
#include "Resources.h"
#include "core/WSVisualData.h"
#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <set>

struct NimInsets
{
    int left{}, top{}, right{}, bottom{};
};

struct NimInput
{
    enum class Key
    {
        Other,
        Up,
        Down,
        Left,
        Right,
        Home,
        End,
        Prev,
        Next,
        Tab,
        Enter,
        Escape,
        Back,
        Delete,
        A,
        C,
        V,
        X,
        Z,
        Space
    };
    Key key = Key::Other;
    bool shift{}, ctrl{};
    std::wstring text;
    char letter = 0;
};

struct NimNode
{
    using Props = std::map<std::string, std::string>;
    std::string tag, style;
    std::wstring name, text;
    Props props;
    NimNode* parent = nullptr;
    std::vector<std::unique_ptr<NimNode>> children;
    std::unique_ptr<NimGrid> grid;
    std::shared_ptr<WSWidget> widget;
    WSConnection hostProperties;
    WSVisualData::Series points;
    WSVisualData::QrCode qr;
    int plot = 0;
    NimRect rect;
    NimInsets margin, padding;
    int width = -1, height = -1;
    int minWidth = 0, minHeight = 0;
    int gap = 0, wrap = 0, tab = 0;
    int scrollX = 0, scrollY = 0;
    int maxX = 0, maxY = 0;
    bool visible = true, enabled = true;
    bool active = false, checked = false;
    bool readonly = false, password = false;
    std::vector<std::wstring> items;
    int index = -1, caret = 0, anchor = 0, offset = 0;
    std::optional<std::wstring> undo;

    std::string Get(const std::string& key, const std::string& fallback = {}) const;
    int Number(const std::string& key, int fallback = 0) const;
    NimInsets Insets(const std::string& key) const;
    bool Editable() const
    {
        return tag == "WSEdit" || tag == "WSDate";
    }
    bool Interactive() const;
    void SyncProperty(const std::wstring& key, const std::wstring& value);
    void Select(int i);
    void SetItems(std::vector<std::wstring> choices, int i = 0);
    bool Choose(const std::wstring& value);
    void SetText(const std::wstring& value);
    void Visit(const std::function<void(NimNode&)>& fn);
    NimNode* Find(const std::wstring& key);
    NimNode* Hit(int x, int y);
    void Add(std::unique_ptr<NimNode> child);
    void Arrange(NimRect area);
    int WrapAt(int available) const;
    void RowLayout(NimRect inner, bool horizontal, int first, int last);
    void Edit(const NimInput& key, const std::function<void(const std::wstring&)>& copy);
    void MoveCaret(NimCanvas& painter, int x, bool extend);
    void PaintEdit(NimCanvas& painter, bool focused, int font, uint32_t color);
};

class NimDocument
{
  public:
    explicit NimDocument(const NimResources& resources);
    // 宿主注册自己绘制的标签，库内无需包含业务类型。
    void RegisterCustomTag(const std::string& tag)
    {
        nodeTags_.insert(tag);
    }
    std::unique_ptr<NimNode> Load(const std::string& path) const;
    uint32_t Color(const std::string& name, uint32_t fallback = 0) const;
    struct Font
    {
        int size = 14;
        bool bold = false;
    };
    Font Typeface(const std::string& name) const;

  private:
    const NimResources& resources_;
    std::set<std::string> nodeTags_ = {"WSCheck",    "WSRadio", "WSToolbar", "WSSelect", "WSEdit",
                                       "WSViewport", "WSDate",  "WSGrid",    "WSVisual"};
    std::map<std::string, NimNode::Props> styles_;
    std::map<std::string, uint32_t> colors_;
    std::map<std::string, Font> fonts_;
};
