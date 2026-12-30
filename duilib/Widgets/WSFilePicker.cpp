#include "WSFiles.h"
#include "duilib/Platform/WSFileDialog.h"
#include <utility>

bool WSFiles::DialogMode() const
{
    return tag != L"WSFileDrop" && tag != L"WSFileExplorer" && !Flag(L"embedded") && Get(L"view") != L"list";
}

// 文件窗口和粘贴路径共用同一套校验。失败时保留上次确认的路径。
bool WSFiles::SetSelection(const std::wstring& value)
{
    try
    {
        const auto path = std::filesystem::absolute(Path(value));
        const bool saving = !FoldersOnly() && Get(L"mode") == L"save";
        const bool valid =
            FoldersOnly()
                ? std::filesystem::is_directory(path)
                : Accepted(path) && (std::filesystem::is_regular_file(path) ||
                                     (saving && !std::filesystem::exists(path) && !path.filename().empty() &&
                                      std::filesystem::is_directory(path.parent_path())));
        if (!value.empty() && valid)
        {
            auto folder = Wide(FoldersOnly() ? path : path.parent_path());
            paths = {Wide(path)};
            directory_ = std::move(folder);
            error_.clear();
            return true;
        }
    }
    catch (const std::exception&)
    {
        // 文件可能在选择窗口关闭前已被移走。
    }
    error_ = FoldersOnly() ? L"请选择有效的文件夹" : L"文件不存在或类型不匹配";
    return false;
}

void WSFiles::Browse()
{
    if (!DialogMode() || showing_ || dialog_)
    {
        return;
    }
    auto keep = weak_from_this().lock();
    WSFileDialog::WSRequest request;
    request.owner = window;
    request.folder = FoldersOnly();
    request.save = !request.folder && Get(L"mode") == L"save";
    request.showHidden = hidden_;
    request.multiple = Flag(L"multiple") && !request.save;
    request.fileName = Get(L"filename");
    request.title = Get(L"title", request.folder ? L"选择文件夹" : request.save ? L"另存为" : L"打开文件");
    request.directory = directory_;
    request.extensions = extensions_;
    auto dialog = std::make_shared<WSFileDialog>();
    showing_ = true;
    error_.clear();
    try
    {
        dialog->Show(request);
        dialog_ = std::move(dialog);
    }
    catch (const std::exception&)
    {
        error_ = L"无法打开选择窗口";
    }
    showing_ = false;
    if (!FinishDialog())
    {
        Refresh();
    }
}

// Windows 在系统窗口关闭时返回，Linux 等桌面选择器结束后再通知应用。
bool WSFiles::FinishDialog()
{
    using State = WSFileDialog::State;
    State state = State::Failed;
    if (dialog_)
    {
        try
        {
            state = dialog_->Poll();
        }
        catch (const std::exception&)
        {
            state = State::Failed;
        }
    }
    if (state == State::Pending)
    {
        return false;
    }
    auto dialog = std::move(dialog_);
    WSChange change;
    if (state == State::Cancelled)
    {
        change.action = L"cancel";
        change.value = Selection();
    }
    else if (state == State::Selected)
    {
        // 多选时先验证所有路径，遇到文件被移走就保留原来的整组选项。
        auto previous = paths;
        auto folder = directory_;
        std::vector<std::wstring> accepted;
        for (const auto& path : dialog->Results())
        {
            if (!SetSelection(path))
            {
                break;
            }
            accepted.push_back(paths.front());
        }
        if (accepted.empty() || accepted.size() != dialog->Results().size())
        {
            paths = std::move(previous);
            directory_ = std::move(folder);
            change = {L"invalid", -1, -1, error_};
        }
        else
        {
            paths = std::move(accepted);
            change = {L"pick", 0, -1, Selection()};
        }
    }
    else
    {
        if (error_.empty())
        {
            error_ = L"无法打开系统选择窗口，可粘贴完整路径";
        }
        change = {L"invalid", -1, -1, error_};
    }
    Refresh();
    Publish(change);
    return true;
}

bool WSFiles::Tick(WSClock::time_point)
{
    return dialog_ && FinishDialog();
}

NimRect WSFiles::PickerArea() const
{
    const int height = std::min(bounds_.h, theme.row + 12);
    return {bounds_.x, bounds_.y + (bounds_.h - height) / 2, bounds_.w, height};
}

NimRect WSFiles::ClearArea() const
{
    auto r = PickerArea();
    if ((paths.empty() && error_.empty()) || r.w < 190)
    {
        return {};
    }
    return {r.Right() - 132, r.y, 30, r.h};
}

int WSFiles::PickerPart(int x, int y) const
{
    if (!PickerArea().Has(x, y))
    {
        return 0;
    }
    return ClearArea().Has(x, y) ? 2 : 1;
}

// 松开鼠标时才显示系统窗口，避免父窗口一直处于鼠标捕获状态。
bool WSFiles::HandlePicker(const WSInput& e)
{
    if (e.type == WSType::Cancel || e.type == WSType::Blur)
    {
        pressed_ = 0;
        return false;
    }
    if (dialog_ || showing_)
    {
        return true;
    }
    if (e.Click())
    {
        pressed_ = PickerPart(e.x, e.y);
        return true;
    }
    if (e.type == WSType::Drop || e.key == WSKey::Paste)
    {
        // 保存必须经过系统覆盖确认，粘贴和拖入只能选择已有文件。
        if (Get(L"mode") == L"save")
        {
            return true;
        }
        auto path = e.text.substr(0, e.text.find_first_of(L"\r\n"));
        if (path.size() > 1 && path.front() == L'"' && path.back() == L'"')
        {
            path = path.substr(1, path.size() - 2);
        }
        if (SetSelection(path))
        {
            Emit(L"pick", 0, paths.front());
        }
        else
        {
            Emit(L"invalid", -1, error_);
        }
        return true;
    }
    if (e.key == WSKey::Copy)
    {
        if (copy && !paths.empty())
        {
            copy(paths.front());
        }
        return true;
    }
    int part = 0;
    if (e.type == WSType::Release)
    {
        part = std::exchange(pressed_, 0);
        if (!part || part != PickerPart(e.x, e.y))
        {
            return false;
        }
    }
    else if (e.key == WSKey::Enter || e.key == WSKey::Space)
    {
        part = 1;
    }
    else if (e.key == WSKey::Delete || e.key == WSKey::Back)
    {
        part = 2;
    }
    else
    {
        return false;
    }
    if (part == 1)
    {
        Browse();
    }
    else if (!error_.empty())
    {
        error_.clear();
    }
    else if (!paths.empty())
    {
        paths.clear();
        Emit(L"clear");
    }
    return true;
}

// 路径过长时保留文件名和右侧目录，复制和回调仍使用完整路径。
std::wstring WSFiles::ShortPath(NimCanvas& p, int width, const std::wstring& path) const
{
    if (width < 10 || p.Width(path, theme.font) <= width)
    {
        return path;
    }
    size_t left = 0, right = path.size();
    while (left < right)
    {
        const auto middle = left + (right - left) / 2;
        size_t start = middle;
        if (path[start] >= 0xdc00 && path[start] <= 0xdfff)
        {
            ++start;
        }
        if (p.Width(L"…" + path.substr(start), theme.font) > width)
        {
            left = middle + 1;
        }
        else
        {
            right = middle;
        }
    }
    if (left < path.size() && path[left] >= 0xdc00 && path[left] <= 0xdfff)
    {
        ++left;
    }
    return L"…" + path.substr(left);
}

void WSFiles::DrawPicker(NimCanvas& p)
{
    auto r = PickerArea();
    const auto clear = ClearArea();
    const int buttonWidth = std::min(94, r.w);
    const int mid = r.y + r.h / 2;
    const NimRect button{r.Right() - buttonWidth, r.y, buttonWidth, r.h};
    const NimRect field{r.x, r.y, r.w - buttonWidth - 8, r.h};
    const bool busy = showing_ || bool(dialog_);
    const auto accent = theme.accent;
    if (field.w > 0)
    {
        p.Fill(field, theme.panel);
        p.Stroke(field, !error_.empty() ? theme.error : hot_ || focused_ ? accent : theme.line);
        const int x = field.x + 13;
        if (FoldersOnly())
        {
            p.Fill({x, mid - 7, 8, 4}, 0xffd7911d);
            p.Fill({x, mid - 5, 18, 12}, 0xffefb945);
            p.Fill({x + 2, mid - 2, 14, 1}, 0xffffdc85);
        }
        else
        {
            p.Stroke({x + 1, mid - 9, 14, 18}, accent);
            for (int dy : {-4, 0, 4})
            {
                p.Fill({x + 4, mid + dy, dy == 4 ? 5 : 8, 1}, accent);
            }
        }
        NimRect textArea{x + 27, r.y, field.w - 49 - clear.w, r.h};
        const auto hint = Get(L"placeholder", FoldersOnly() ? L"请选择文件夹" : L"请选择文件");
        const auto value = paths.empty() ? hint : ShortPath(p, textArea.w, paths.front());
        if (error_.empty())
        {
            Label(p, textArea, value, paths.empty() ? theme.muted : theme.ink);
        }
        else
        {
            Label(p, textArea, error_, theme.error);
        }
        if (clear.w)
        {
            Label(p, clear, L"×", clear.Has(mouseX_, mouseY_) ? theme.error : theme.muted, 1, true);
        }
    }
    const auto color = busy            ? theme.muted
                       : pressed_ == 1 ? Mix(accent, 0xff000000, .18)
                       : hot_          ? Mix(accent, 0xffffffff, .09)
                                       : accent;
    p.Fill(button, color);
    Label(p, button, busy ? L"选择中…" : Get(L"button", L"浏览…"), 0xffffffff, 1, true);
}

void WSFiles::DrawDrop(NimCanvas& p)
{
    auto r = bounds_.Inset(2, 2);
    if (r.w < 1 || r.h < 1)
    {
        return;
    }
    p.Fill(r, Mix(theme.surface, theme.tint, hot_ ? .8 : .35));
    p.Stroke(r, hot_ ? theme.accent : theme.line);
    int y = r.y + r.h / 2;
    if (r.h >= 92)
    {
        int x = r.x + r.w / 2;
        p.Line(x, y - 30, x, y - 12, theme.accent, 2);
        p.Line(x - 6, y - 24, x, y - 30, theme.accent, 2);
        p.Line(x + 6, y - 24, x, y - 30, theme.accent, 2);
        p.Fill({x - 12, y - 7, 24, 2}, theme.accent);
        p.Fill({x - 12, y - 13, 2, 6}, theme.accent);
        p.Fill({x + 10, y - 13, 2, 6}, theme.accent);
        y += 16;
    }
    auto label = text.empty() ? L"拖入文件或粘贴路径" : text;
    if (paths.size() == 1)
    {
        label = ShortPath(p, r.w - 24, paths.front());
    }
    else if (!paths.empty())
    {
        label = L"已接收 " + std::to_wstring(paths.size()) + L" 个路径";
    }
    Label(p, {r.x + 10, y - 13, r.w - 20, 26}, label, paths.empty() ? theme.muted : theme.ink, 1);
}
