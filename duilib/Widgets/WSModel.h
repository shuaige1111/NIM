#pragma once
#include "WSFoundation.h"

struct WSRecord
{
    std::wstring id;
    std::vector<std::wstring> cells;
    int depth = 0;
};

struct WSCellEdit
{
    size_t row, column;
    std::wstring value;
};

struct WSModelChange
{
    enum class Kind
    {
        Reset,
        Cells,
        Insert,
        Remove
    };
    Kind kind = Kind::Reset;
    size_t firstRow = 0, lastRow = 0, firstColumn = 0, lastColumn = 0;
};

class WS_UI_API WSAbstractItemModel : public std::enable_shared_from_this<WSAbstractItemModel>
{
  public:
    virtual ~WSAbstractItemModel() = default;
    virtual size_t Size() const = 0;
    virtual WSRecord At(size_t index) const = 0;
    virtual bool Edit(size_t index, size_t column, const std::wstring& value) = 0;
    virtual bool EditBatch(const std::vector<WSCellEdit>& edits);
    virtual int Locate(const std::wstring& id) const;
    WSConnection Observe(std::function<void()> handler);
    WSConnection ObserveChanges(std::function<void(const WSModelChange&)> handler);

  protected:
    void Changed(const WSModelChange& change = {});

  private:
    std::map<size_t, std::function<void(const WSModelChange&)>> listeners_;
    size_t serial_ = 0;
};

class WS_UI_API WSTableModel : public WSAbstractItemModel
{
  public:
    size_t Size() const override;
    WSRecord At(size_t index) const override;
    int Locate(const std::wstring& id) const override;
    bool Edit(size_t index, size_t column, const std::wstring& value) override;
    bool EditBatch(const std::vector<WSCellEdit>& edits) override;
    bool Reset(std::vector<WSRecord> rows);
    bool Append(WSRecord row);
    bool Remove(const std::wstring& id);

  private:
    std::vector<WSRecord> rows_;
    std::map<std::wstring, size_t> lookup_;
};

class WS_UI_API WSTreeModel final : public WSTableModel
{
  public:
    bool AddChild(const std::wstring& parent, WSRecord row);
    bool RemoveBranch(const std::wstring& id);
};

class WS_UI_API WSSortFilterModel final : public WSAbstractItemModel
{
  public:
    void Source(const std::shared_ptr<WSAbstractItemModel>& source);
    void Sort(int column, bool descending = false);
    int Locate(const std::wstring& id) const override;
    void Filter(const std::wstring& keyword, int column = -1);
    size_t Size() const override;
    WSRecord At(size_t index) const override;
    bool Edit(size_t index, size_t column, const std::wstring& value) override;
    bool EditBatch(const std::vector<WSCellEdit>& edits) override;

  private:
    void Rebuild();
    int sort_ = -1, filter_ = -1;
    bool desc_ = false;
    std::wstring query_;
    std::vector<size_t> index_;
    std::map<std::wstring, size_t> lookup_;
    std::shared_ptr<WSAbstractItemModel> source_;
    WSConnection observer_;
};

class WS_UI_API WSSelectionModel final : public std::enable_shared_from_this<WSSelectionModel>
{
  public:
    void Select(const std::wstring& id, bool extend = false);
    bool Contains(const std::wstring& id) const;
    const std::wstring& Current() const;
    WSConnection Observe(std::function<void()> callback);

  private:
    std::set<std::wstring> selection_;
    std::wstring current_;
    size_t next_ = 0;
    std::map<size_t, std::function<void()>> callbacks_;
};

struct WSItemDelegate
{
    enum class Kind
    {
        Text,
        Number,
        Check,
        Choice,
        Progress,
        Color,
        Date,
        ReadOnly,
        ColorList
    };
    Kind type = Kind::Text;
    std::vector<std::wstring> choices;
    std::function<bool(const std::wstring&)> valid;
    // step 大于零时在数值单元格右侧显示上下箭头。
    double step = 0, minimum = -1e100, maximum = 1e100, initial = 0;
    bool integral = false;
    // 下拉框可单独设置显示名称，模型仍接收 choices 中的原始值。
    std::vector<std::wstring> choiceLabels;
};
