#pragma once
#include "WSWidget.h"
#include <filesystem>

class WSFileDialog;

class WS_UI_API WSFiles : public WSWidget
{
  public:
    bool AcceptsText() const override
    {
        return true;
    }
    bool Open(const std::wstring& folder);
    // 从界面线程打开文件或文件夹选择窗口，结果通过 changed 通知。
    void Browse();
    bool Animated() const override
    {
        return bool(dialog_);
    }
    bool Tick(WSClock::time_point now) override;
    const std::wstring& Directory() const
    {
        return directory_;
    }
    std::wstring Selection() const;
    std::vector<std::wstring> paths;

  protected:
    explicit WSFiles(const std::wstring& type) : WSWidget(type)
    {
    }
    void Load() override;
    void Draw(NimCanvas& p) override;
    bool Handle(const WSInput& e) override;

  private:
    struct WSEntry
    {
        std::wstring name;
        bool folder = false;
    };
    int first_ = 0, scrollGrab_ = -1;
    std::wstring directory_, error_, home_;
    std::vector<WSEntry> entries_;
    std::vector<std::wstring> history_, extensions_;
    bool hidden_ = false;
    std::shared_ptr<WSFileDialog> dialog_;
    bool showing_ = false;
    int pressed_ = 0;
    bool DialogMode() const;
    bool SetSelection(const std::wstring& value);
    bool FinishDialog();
    bool HandlePicker(const WSInput& event);
    void DrawPicker(NimCanvas& painter);
    void DrawDrop(NimCanvas& painter);
    NimRect PickerArea() const;
    NimRect ClearArea() const;
    int PickerPart(int x, int y) const;
    std::wstring ShortPath(NimCanvas& painter, int width, const std::wstring& path) const;
    bool FoldersOnly() const
    {
        return tag == L"WSDirectoryPicker" || Get(L"mode") == L"directory";
    }
    bool Accepted(const std::filesystem::path& path) const;
    int PageSize() const;
    int MaxFirst() const;
    NimRect ScrollThumb() const;
    void Navigate(const std::wstring& directory, bool remember = true);
    void SelectEntry(int index);
    void ActivateEntry(bool enterFolder);
    void Pick(const std::wstring& path);
    static std::filesystem::path Path(const std::wstring& path);
    static std::wstring Wide(const std::filesystem::path& path);
};

class WS_UI_API WSFilePicker final : public WSFiles
{
  public:
    WSFilePicker() : WSFiles(L"WSFilePicker")
    {
    }
};

class WS_UI_API WSDirectoryPicker final : public WSFiles
{
  public:
    WSDirectoryPicker() : WSFiles(L"WSDirectoryPicker")
    {
    }
};

class WS_UI_API WSFileDrop final : public WSFiles
{
  public:
    WSFileDrop() : WSFiles(L"WSFileDrop")
    {
    }
};

// 复用路径导航、类型过滤和滚动逻辑，始终展示目录内容。
class WS_UI_API WSFileExplorer final : public WSFiles
{
  public:
    WSFileExplorer() : WSFiles(L"WSFileExplorer")
    {
    }
};
