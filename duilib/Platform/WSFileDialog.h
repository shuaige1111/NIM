#pragma once
#include "duilib/Widgets/WSWidget.h"
#include <string>
#include <vector>

// 平台只负责显示选择窗口，路径校验和事件通知由 WSFiles 统一处理。
class WS_UI_API WSFileDialog final
{
  public:
    struct WSRequest
    {
        uintptr_t owner = 0;
        bool folder = false;
        bool save = false;
        bool showHidden = false;
        bool multiple = false;
        std::wstring fileName;
        std::wstring title;
        std::wstring directory;
        std::vector<std::wstring> extensions;
    };

    enum class State
    {
        Pending,
        Selected,
        Cancelled,
        Failed
    };

    WSFileDialog() = default;
    ~WSFileDialog();
    WSFileDialog(const WSFileDialog&) = delete;
    WSFileDialog& operator=(const WSFileDialog&) = delete;

    void Show(const WSRequest& request);
    State Poll();
    void Cancel();
    const std::wstring& Result() const
    {
        return path_;
    }
    const std::vector<std::wstring>& Results() const
    {
        return paths_;
    }

  private:
    State state_ = State::Failed;
    std::wstring path_;
    std::vector<std::wstring> paths_;
    bool multiple_ = false;
#ifdef _WIN32
    void* active_ = nullptr;
#else
    int child_ = 0;
    int output_ = -1;
    std::string bytes_;
    void CloseOutput();
    void ReadOutput();
#endif
};
