#pragma once
#include "WSPaint.h"

// 编辑器保存原文，行号和语法颜色只在绘制时生成。
class WS_UI_API WSCodeEditor final : public WSWidget
{
  public:
    WSCodeEditor() : WSWidget(L"WSCodeEditor")
    {
    }
    void SetText(std::wstring value);
    bool Undo();
    bool Redo();
    bool Find(const std::wstring& query);
    bool AcceptsText() const override
    {
        return !Flag(L"readonly");
    }

  private:
    struct Snapshot
    {
        std::wstring value;
        size_t caret, anchor;
    };
    std::vector<Snapshot> undo_, redo_;
    std::vector<size_t> starts_{0};
    size_t caret_ = 0, anchor_ = 0;
    int first_ = 0, horizontal_ = 0, advance_ = 8;
    bool dragging_ = false;
    int Row(size_t pos) const;
    int Page() const;
    size_t End(int row) const;
    int Columns(size_t start, size_t end) const;
    size_t Offset(int row, int columns) const;
    void Index();
    void Reveal();
    void Replace(const std::wstring& value);
    bool Restore(std::vector<Snapshot>& from, std::vector<Snapshot>& to);
    void Load() override;
    bool UpdateProperty(const std::wstring& key, const std::wstring& value) override;
    void Draw(NimCanvas& p) override;
    void DrawLine(NimCanvas& p, int row, int y);
    bool Handle(const WSInput& e) override;
};

class WS_UI_API WSDiffViewer final : public WSWidget
{
  public:
    WSDiffViewer() : WSWidget(L"WSDiffViewer")
    {
    }
    void Compare(const std::wstring& before, const std::wstring& after);
    size_t Changes() const
    {
        return changed_.size();
    }
    bool Next(bool reverse = false);

  private:
    struct Difference
    {
        int left, right;
    };
    std::vector<std::wstring> left_, right_;
    std::vector<Difference> rows_;
    std::vector<int> changed_;
    int first_ = 0, offset_ = 0;
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
};

class WS_UI_API WSReportViewer final : public WSWidget
{
  public:
    WSReportViewer() : WSWidget(L"WSReportViewer")
    {
    }
    void SetPages(std::vector<std::wstring> pages);
    void GoTo(int page);
    int PageCount() const
    {
        return int(pages_.size());
    }

  private:
    std::vector<std::wstring> pages_;
    int scroll_ = 0, limit_ = 0;
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;
};
