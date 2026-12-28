#include "duilib/Platform/WSFileDialog.h"
#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <memory>

// 对话框在调用方的 UI 线程运行，已有的 COM 初始化次数在退出时保持不变。
class WSDialogApartment final
{
  public:
    WSDialogApartment() : status_(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))
    {
    }
    ~WSDialogApartment()
    {
        if (SUCCEEDED(status_))
        {
            ::CoUninitialize();
        }
    }
    bool Ready() const
    {
        return SUCCEEDED(status_);
    }

  private:
    HRESULT status_;
};

WSFileDialog::~WSFileDialog() = default;

// 让系统负责快速访问、磁盘、地址栏、搜索和新建文件夹。确认后只取文件系统路径。
void WSFileDialog::Show(const WSRequest& request)
{
    using Microsoft::WRL::ComPtr;
    WSDialogApartment apartment;
    if (!apartment.Ready())
    {
        return;
    }
    ComPtr<IFileDialog> dialog;
    const auto& kind = request.save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog;
    if (FAILED(::CoCreateInstance(kind, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(dialog.GetAddressOf()))))
    {
        return;
    }
    FILEOPENDIALOGOPTIONS options{};
    if (FAILED(dialog->GetOptions(&options)))
    {
        return;
    }
    options |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT;
    if (request.save)
    {
        options |= FOS_OVERWRITEPROMPT;
        options &= ~FOS_FILEMUSTEXIST;
        if (!request.extensions.empty() && request.extensions.front().size() > 1)
        {
            dialog->SetDefaultExtension(request.extensions.front().c_str() + 1);
        }
    }
    else if (request.folder)
    {
        options |= FOS_PICKFOLDERS;
        options &= ~FOS_FILEMUSTEXIST;
    }
    else
    {
        options |= FOS_FILEMUSTEXIST;
    }
    if (request.showHidden)
    {
        options |= FOS_FORCESHOWHIDDEN;
    }
    if (FAILED(dialog->SetOptions(options)))
    {
        return;
    }
    dialog->SetTitle(request.title.c_str());
    if (!request.directory.empty())
    {
        ComPtr<IShellItem> initial;
        if (SUCCEEDED(::SHCreateItemFromParsingName(request.directory.c_str(), nullptr,
                                                    IID_PPV_ARGS(initial.GetAddressOf()))))
        {
            dialog->SetFolder(initial.Get());
        }
    }

    std::wstring pattern;
    if (!request.folder && !request.extensions.empty())
    {
        for (const auto& suffix : request.extensions)
        {
            if (!pattern.empty())
            {
                pattern += L";";
            }
            pattern += L"*" + suffix;
        }
        const COMDLG_FILTERSPEC filter{L"支持的文件", pattern.c_str()};
        if (FAILED(dialog->SetFileTypes(1, &filter)))
        {
            return;
        }
    }

    auto owner = reinterpret_cast<HWND>(request.owner);
    const HRESULT hr = dialog->Show(::IsWindow(owner) ? owner : nullptr);
    if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
    {
        state_ = State::Cancelled;
        return;
    }
    ComPtr<IShellItem> item;
    if (FAILED(hr) || FAILED(dialog->GetResult(item.GetAddressOf())))
    {
        return;
    }
    PWSTR path = nullptr;
    if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) || !path)
    {
        return;
    }
    std::unique_ptr<wchar_t, decltype(&::CoTaskMemFree)> release(path, ::CoTaskMemFree);
    path_ = path;
    state_ = State::Selected;
}

WSFileDialog::State WSFileDialog::Poll()
{
    return state_;
}
