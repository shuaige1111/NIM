#pragma once
#include "duilib/Widgets/WSControls.h"
#include <stdexcept>
#include <optional>

struct WSXmlElement
{
    std::wstring tag;
    WSWidget::WSProps props;
    std::vector<WSXmlElement> children;
};

class WSLayoutReader final
{
  public:
    static bool Read(const std::string& bytes, WSXmlElement& root, std::wstring& error);
};

class WSDesigner final
{
  public:
    using WSLookup = std::function<std::shared_ptr<WSWidget>(const std::wstring&)>;
    void Bind(WSLookup lookup);
    void OpenFile(const std::wstring& path);
    std::function<void(const std::wstring&)> focus;

  private:
    using Props = WSWidget::WSProps;
    using Spec = WSControlInfo;
    struct Item
    {
        std::wstring tag;
        NimRect rect;
        Props props;
        int parent = -1;
        std::shared_ptr<const WSXmlElement> missing;
    };
    struct Page
    {
        std::vector<Item> items;
        std::optional<Props> window;
        Props canvas;
        int selected = -1;
    };
    struct InlineEdit
    {
        int index = -1, row = -1, column = -1;
        NimRect rect{};
        std::wstring field;
        std::shared_ptr<WSClearEdit> control;
    };
    struct Table
    {
        std::vector<std::wstring> titles, widths, groups;
        std::vector<std::vector<std::wstring>> rows;
        explicit Table(const Item& item);
        void Store(Item& item) const;
        int Width(int col, int width) const;
    };
    WSLookup lookup_;
    Page page_;
    std::map<std::wstring, Props> previewProperties_;
    std::vector<Page> undo_, redo_;
    std::vector<std::shared_ptr<WSWidget>> preview_;
    std::vector<std::vector<int>> children_;
    std::vector<NimRect> rectangles_;
    std::vector<std::wstring> fields_, palette_;
    std::wstring status_ = L"从左侧拖动控件到画布，也可以打开 XML 文件。";
    std::wstring source_, pendingType_, lastError_;
    int serial_ = 0, mode_ = 0, grab_ = -1, over_ = -1;
    int paletteFirst_ = 0, paletteIndex_ = -1, paletteHot_ = -1;
    int column_ = 0, row_ = -1, viewX_ = 0, viewY_ = 0;
    bool resize_ = false, dragging_ = false, dropping_ = false;
    int detailRow_ = -1, destination_ = -2;
    std::vector<int> order_;
    std::set<int> selection_;
    WSConnection previewChanges_;
    std::shared_ptr<WSCanvasEditor> rootLayout_ = std::make_shared<WSCanvasEditor>();
    NimRect marquee_{};
    bool boxing_ = false, pageSelected_ = false;
    void BindLayout();
    void PrepareLayout(WSCanvasEditor& layout, NimRect rect, const std::vector<int>& list);
    void ApplyLayout(const std::wstring& mode);
    void BreakLayout();
    void MoveItem(int delta);
    void Reindex(const std::vector<std::vector<int>>& tree, int selected);
    void ToggleSelection(int index);
    void SelectPage();
    bool LayoutInput(const WSInput& e);
    void DrawSelection(NimCanvas& p);
    static bool Automatic(const Props& props);
    bool Managed(int index) const;
    bool UsesTracks(int index) const;
    std::wstring TrackValue(int index) const;
    bool SetTrack(int index, const std::wstring& value);
    void MoveTo(int parent);
    bool ApplyPage(const std::wstring& key, const std::wstring& value);
    std::wstring PageValue(const std::wstring& key) const;
    static bool ValidTracks(const std::wstring& value);
    void EraseTrack(int index);
    void SnapshotPositions(int parent);
    int x_ = 0, y_ = 0;
    NimRect original_{}, area_{}, drop_{};
    InlineEdit inline_;
    template <class T = WSWidget> std::shared_ptr<T> Get(const wchar_t* name) const
    {
        auto item = std::dynamic_pointer_cast<T>(lookup_(name));
        if (!item)
        {
            throw std::runtime_error("Designer control unavailable");
        }
        return item;
    }
    int Active() const
    {
        return page_.selected;
    }
    Item* Current();
    static const Spec& Definition(const std::wstring& type);
    static std::wstring Caption(const std::wstring& field);
    static WSItemDelegate Delegate(const std::wstring& key, const std::wstring& tag);
    static std::vector<std::wstring> Split(const std::wstring& value, wchar_t separator);
    static std::wstring Join(const std::vector<std::wstring>& parts, wchar_t separator);
    static bool IsTable(const std::wstring& type);
    static bool IsContainer(const std::wstring& type);
    static bool IsLayout(const std::wstring& type);
    static int Integer(const std::wstring& value, int fallback);
    static std::wstring Value(const Item& item, const std::wstring& key);
    static std::wstring Wide(const std::string& value);
    static std::string Utf8(const std::wstring& value);
    std::wstring NextName(const Page& page);
    void Save();
    void Step(bool forward);
    void Add(const std::wstring& type, NimRect rect, int parent);
    void Remove();
    void Select(int index);
    void Update(bool keep = false);
    void BindProperties();
    void Describe(bool keep = false);
    void ShowField(int row);
    bool Apply(const std::wstring& name, const std::wstring& value);
    void Status(const std::wstring& text);
    void BindPalette();
    void FilterPalette(const std::wstring& query);
    bool PaletteInput(const WSInput& e);
    void DrawPalette(NimCanvas& p, NimRect area);
    void CancelDrop();
    int DropParent(int x, int y) const;
    void BindCanvas();
    void Paint(NimCanvas& p, NimRect r);
    void PaintItem(NimCanvas& p, int index, NimRect rect);
    NimRect ChildRect(int index, int slot) const;
    int Hit(int x, int y) const;
    bool Input(const WSInput& e);
    bool PreviewInput(const WSInput& e);
    void BindTable();
    std::wstring ColumnField(const std::wstring& key) const;
    bool EditColumn(const std::wstring& key, const std::wstring& value);
    void EditTable(const std::wstring& command);
    void CellAt(const Item& item, NimRect rect, int x, int y);
    void BeginInline(NimRect rect);
    bool FinishInline(bool commit);
    bool InlineInput(const WSInput& e);
    void BindFiles();
    bool ChangeMode(int mode);
    void WriteFile(const std::wstring& path);
    bool ApplySource();
    std::wstring ExportXml() const;
    bool ImportXml(const std::wstring& data);
    bool AppendXml(Page& page, const WSXmlElement& node, int parent, NimRect rect);
    static std::wstring Escape(const std::wstring& value);
    static bool Name(const std::wstring& value);
};
