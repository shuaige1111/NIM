#pragma once
#include <cstdint>
#include <string>
#include <vector>

// 平台只负责显示选择窗口，路径校验和事件通知由 WSFiles 统一处理。
class WSFileDialog final
{
  public:
    struct WSRequest
    {
        uintptr_t owner = 0;
        bool folder = false;
        bool save = false;
        bool showHidden = false;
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
    const std::wstring& Result() const
    {
        return path_;
    }

  private:
    State state_ = State::Failed;
    std::wstring path_;
#ifndef _WIN32
    int child_ = 0;
    int output_ = -1;
    std::string bytes_;
    void CloseOutput();
    void ReadOutput();
#endif
};
