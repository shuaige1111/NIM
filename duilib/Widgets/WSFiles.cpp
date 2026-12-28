#include "WSFiles.h"

#include <codecvt>
#include <cstdlib>
#include <cwctype>
#include <locale>

std::filesystem::path WSFiles::Path(const std::wstring& path)
{
#ifdef _WIN32
    return path;
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>().to_bytes(path);
#endif
}

std::wstring WSFiles::Wide(const std::filesystem::path& path)
{
#ifdef _WIN32
    return path.wstring();
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(path.native());
#endif
}

void WSFiles::Load()
{
    dialog_.reset();
    pressed_ = 0;
    paths.clear();
    directory_.clear();
    error_.clear();
    entries_.clear();
    history_.clear();
    extensions_.clear();
    if (tag == L"WSFileDrop")
    {
        return;
    }
    hidden_ = Flag(L"showhidden");
#ifdef _WIN32
    if (const auto* value = _wgetenv(L"USERPROFILE"))
    {
        home_ = value;
    }
#else
    if (const auto* value = std::getenv("HOME"))
    {
        home_ = Wide(value);
    }
#endif
    for (auto suffix : Split(Get(L"extensions"), L';'))
    {
        if (suffix.empty() || suffix == L"*" || suffix == L"*.*")
        {
            extensions_.clear();
            break;
        }
        if (suffix.front() == L'*')
        {
            suffix.erase(0, 1);
        }
        if (!suffix.empty() && suffix.front() != L'.')
        {
            suffix.insert(0, 1, L'.');
        }
        std::transform(suffix.begin(), suffix.end(), suffix.begin(),
                       [](wchar_t c)
                       {
                           return std::towlower(c);
                       });
        extensions_.push_back(suffix);
    }
    if (DialogMode())
    {
        const auto initial = Get(L"path");
        if (!initial.empty() && !Flag(L"defer"))
        {
            Open(initial);
        }
        if (auto value = Get(L"value"); !value.empty())
        {
            SetSelection(value);
        }
    }
    else if (!Flag(L"defer"))
    {
        Open(Get(L"path", L"."));
    }
}

bool WSFiles::Accepted(const std::filesystem::path& path) const
{
    if (FoldersOnly())
    {
        return false;
    }
    if (extensions_.empty())
    {
        return true;
    }
    auto ext = Wide(path.extension());
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](wchar_t c)
                   {
                       return std::towlower(c);
                   });
    return std::find(extensions_.begin(), extensions_.end(), ext) != extensions_.end();
}

// 新目录读取成功才替换列表，路径无效时仍可返回上一层。
bool WSFiles::Open(const std::wstring& folder)
{
    try
    {
        auto path = std::filesystem::absolute(Path(folder)).lexically_normal();
        if (!path.has_filename() && path != path.root_path())
        {
            path = path.parent_path();
        }
        // 系统对话框自行列出目录，控件只需记住下次打开的位置。
        if (DialogMode())
        {
            if (!std::filesystem::is_directory(path))
            {
                return false;
            }
            directory_ = Wide(path);
            error_.clear();
            Refresh();
            return true;
        }
        std::vector<WSEntry> entries;
        for (const auto& file : std::filesystem::directory_iterator(path))
        {
            std::error_code ec;
            const bool dir = file.is_directory(ec);
            if (ec || (!dir && (!file.is_regular_file(ec) || !Accepted(file.path()))))
            {
                continue;
            }
            std::wstring name;
            try
            {
                name = Wide(file.path().filename());
            }
            catch (const std::range_error&)
            {
                continue;
            }
            if (!hidden_ && !name.empty() && name.front() == L'.')
            {
                continue;
            }
            entries.push_back({name, dir});
        }
        std::sort(entries.begin(), entries.end(),
                  [](const auto& a, const auto& b)
                  {
                      return a.folder != b.folder ? a.folder > b.folder : a.name < b.name;
                  });
        entries_ = std::move(entries);
        directory_ = Wide(path);
        paths.clear();
        error_.clear();
        first_ = 0;
        scrollGrab_ = selected = -1;
        Refresh();
        return true;
    }
    catch (const std::exception&)
    {
        error_ = L"无法访问目录";
        Refresh();
        return false;
    }
}

void WSFiles::Navigate(const std::wstring& folder, bool remember)
{
    const auto old = directory_;
    if (!Open(folder))
    {
        return;
    }
    if (remember && !old.empty() && directory_ != old)
    {
        history_.push_back(old);
    }
    Emit(L"navigate", -1, directory_);
}

std::wstring WSFiles::Selection() const
{
    if (DialogMode())
    {
        return paths.empty() ? std::wstring{} : paths.front();
    }
    if (selected < 0 || selected >= int(entries_.size()))
    {
        return FoldersOnly() ? directory_ : L"";
    }
    return Wide(Path(directory_) / Path(entries_[selected].name));
}

int WSFiles::PageSize() const
{
    return std::max(1, bounds_.h / theme.row - 1);
}

int WSFiles::MaxFirst() const
{
    return std::max(0, int(entries_.size()) - PageSize());
}

NimRect WSFiles::ScrollThumb() const
{
    int height = bounds_.h - theme.row;
    if (!MaxFirst() || height < 16)
    {
        return {};
    }
    int size = std::max(16, int(double(height) * PageSize() / entries_.size()));
    const int y = bounds_.y + theme.row + int(double(height - size) * first_ / MaxFirst());
    return {bounds_.Right() - 11, y, 10, size};
}

void WSFiles::Draw(NimCanvas& p)
{
    auto r = bounds_;
    if (tag == L"WSFileDrop")
    {
        return DrawDrop(p);
    }
    if (DialogMode())
    {
        return DrawPicker(p);
    }
    first_ = std::clamp(first_, 0, MaxFirst());
    const int h = theme.row;
    const int tools = r.w >= 395 ? 4 : 2;
    const int confirm = Flag(L"embedded") ? 0 : 66;
    for (int i = 0; i < tools; ++i)
    {
        const wchar_t* title = i == 0 ? L"返回" : i == 1 ? L"上级" : i == 2 ? L"主目录" : L"隐藏项";
        Button(p, {r.x + i * 56, r.y, 55, h}, title, i == 3 && hidden_);
    }
    const int left = tools * 56 + 6;
    NimRect label{r.x + left, r.y, std::max(0, r.w - left - confirm - 5), h};
    auto title = Flag(L"embedded") ? std::to_wstring(entries_.size()) + L" 项" : directory_;
    Label(p, label, error_.empty() ? title : error_, error_.empty() ? theme.muted : theme.error);
    if (confirm)
    {
        Button(p, {r.Right() - confirm, r.y, confirm, h}, L"选择", true);
    }
    if (entries_.empty())
    {
        Label(p, {r.x, r.y + h, r.w, r.h - h}, L"没有符合条件的项目", theme.muted, 1);
    }
    for (int i = first_; i < int(entries_.size()); ++i)
    {
        NimRect row{r.x, r.y + (i - first_ + 1) * h, r.w - 14, h};
        if (row.y >= r.Bottom())
        {
            break;
        }
        const auto& entry = entries_[i];
        if (i == selected || row.Has(mouseX_, mouseY_))
        {
            p.Fill(row, i == selected ? theme.tint : theme.panel);
        }
        const int x = row.x + 9, y = row.y + h / 2;
        if (entry.folder)
        {
            p.Fill({x, y - 6, 7, 4}, 0xffd49322);
            p.Fill({x, y - 4, 15, 10}, 0xffefb945);
        }
        else
        {
            p.Stroke({x + 2, y - 7, 11, 14}, theme.muted);
            for (int dy : {-3, 0, 3})
            {
                p.Fill({x + 4, y + dy, 7, 1}, theme.muted);
            }
        }
        const int detail = r.w > 410 ? 82 : 0;
        Label(p, {row.x + 32, row.y, row.w - 36 - detail, h}, entry.name);
        if (detail)
        {
            Label(p, {row.Right() - detail, row.y, detail, h},
                  entry.folder ? L"文件夹" : Wide(Path(entry.name).extension()), theme.muted);
        }
    }
    if (const auto thumb = ScrollThumb(); thumb.h)
    {
        p.Fill(thumb, scrollGrab_ >= 0 ? theme.accent : theme.line);
    }
}

// 单击只选中，双击目录进入，双击文件或回车确认。
void WSFiles::SelectEntry(int index)
{
    if (index < 0 || index >= int(entries_.size()))
    {
        return;
    }
    selected = index;
    first_ = std::clamp(first_, std::max(0, index - PageSize() + 1), index);
    paths.clear();
    Emit(L"select", index, Selection(), entries_[index].folder ? 1 : 0);
}

void WSFiles::ActivateEntry(bool enterFolder)
{
    const auto path = Selection();
    if (path.empty())
    {
        return;
    }
    if (selected >= 0 && entries_[selected].folder && (enterFolder || !FoldersOnly()))
    {
        Navigate(path);
    }
    else
    {
        paths.clear();
        Pick(path);
    }
}

void WSFiles::Pick(const std::wstring& path)
{
    try
    {
        auto candidate = Path(path);
        if (std::filesystem::is_directory(candidate))
        {
            if ((tag == L"WSFilePicker" || tag == L"WSFileExplorer") && !FoldersOnly())
            {
                Navigate(path);
                return;
            }
        }
        else if (!std::filesystem::is_regular_file(candidate) || !Accepted(candidate))
        {
            return;
        }
        paths.push_back(path);
        Emit(L"pick", int(paths.size()) - 1, path);
    }
    catch (const std::exception&)
    {
        error_ = L"无效路径";
    }
}

bool WSFiles::Handle(const WSInput& e)
{
    if (DialogMode())
    {
        return HandlePicker(e);
    }
    if (e.type == WSType::Drop || e.key == WSKey::Paste)
    {
        paths.clear();
        for (auto s : Split(e.text, L'\n'))
        {
            if (!s.empty() && s.back() == L'\r')
            {
                s.pop_back();
            }
            if (!s.empty())
            {
                Pick(s);
            }
        }
        return true;
    }
    if (tag == L"WSFileDrop")
    {
        return false;
    }
    if (e.type == WSType::Release || e.type == WSType::Cancel || e.type == WSType::Blur)
    {
        scrollGrab_ = -1;
        return true;
    }
    const int height = theme.row;
    if (e.type == WSType::Move && scrollGrab_ >= 0)
    {
        const int range = bounds_.h - height - ScrollThumb().h;
        if (range > 0)
        {
            first_ = std::clamp(int(double(e.y - bounds_.y - height - scrollGrab_) * MaxFirst() / range), 0,
                                MaxFirst());
        }
        return true;
    }
    if (e.type == WSType::Wheel)
    {
        first_ = std::clamp(first_ + 3 * e.delta, 0, MaxFirst());
        return true;
    }
    if (e.type == WSType::Key)
    {
        if (e.key == WSKey::Enter)
        {
            ActivateEntry(true);
        }
        else if (e.key == WSKey::Back)
        {
            Navigate(Wide(Path(directory_).parent_path()));
        }
        else if (e.key == WSKey::Home || e.key == WSKey::End)
        {
            SelectEntry(e.key == WSKey::Home ? 0 : int(entries_.size()) - 1);
        }
        else if ((e.key == WSKey::Up || e.key == WSKey::Down) && !entries_.empty())
        {
            SelectEntry(std::clamp(selected + (e.key == WSKey::Up ? -1 : 1), 0, int(entries_.size()) - 1));
        }
        else
        {
            return false;
        }
        return true;
    }
    if (!e.Click())
    {
        return false;
    }
    int row = (e.y - bounds_.y) / height;
    if (!row)
    {
        const int button = (e.x - bounds_.x) / 56;
        if (!Flag(L"embedded") && e.x >= bounds_.Right() - 66)
        {
            ActivateEntry(false);
        }
        else if (button == 0 && !history_.empty())
        {
            const auto last = history_.back();
            Navigate(last, false);
            history_.pop_back();
        }
        else if (button == 1)
        {
            Navigate(Wide(Path(directory_).parent_path()));
        }
        else if (button == 2 && bounds_.w >= 395 && !home_.empty())
        {
            Navigate(home_);
        }
        else if (button == 3 && bounds_.w >= 395)
        {
            hidden_ = !hidden_;
            Navigate(directory_);
        }
        return true;
    }
    if (e.x >= bounds_.Right() - 14 && MaxFirst())
    {
        auto thumb = ScrollThumb();
        if (thumb.Has(e.x, e.y))
        {
            scrollGrab_ = e.y - thumb.y;
        }
        else
        {
            first_ = std::clamp(first_ + (e.y < thumb.y ? -1 : 1) * PageSize(), 0, MaxFirst());
        }
        return true;
    }
    const int index = first_ + row - 1;
    if (index >= int(entries_.size()))
    {
        return true;
    }
    if (e.type == WSType::Double && index == selected)
    {
        ActivateEntry(true);
    }
    else
    {
        SelectEntry(index);
    }
    return true;
}
