#include "WSGalleryData.h"
#include "WSGalleryArtwork.h"

// 示例只在内存中保留最近确认的路径，重复选择时将它移到第一行。
void WSGalleryData::RecordPath(const std::wstring& source, const std::wstring& path)
{
    const auto split = path.find_last_of(L"/\\");
    auto name = split == std::wstring::npos ? path : path.substr(split + 1);
    if (name.empty())
    {
        name = path;
    }
    auto previous = std::find_if(recentPaths_.begin(), recentPaths_.end(),
                                 [&](const auto& row)
                                 {
                                     return row.back() == path;
                                 });
    if (previous != recentPaths_.end())
    {
        recentPaths_.erase(previous);
    }
    recentPaths_.insert(recentPaths_.begin(), {source, name, path});
    if (recentPaths_.size() > 20)
    {
        recentPaths_.pop_back();
    }

    auto table = Get<WSGridEx>(L"recentPaths");
    table->SetRows(recentPaths_);
    table->selected = 0;
    Get(L"pathDetail")->Refresh();
    Notify(source + L"    " + path);
}

void WSGalleryData::BindFiles()
{
    for (auto key : {L"file", L"folder", L"drop"})
    {
        Get(key)->changed = [this, key](const WSChange& e)
        {
            auto tag = Get(key)->tag;
            if (e.action == L"pick")
            {
                const auto source = tag == L"WSFilePicker"        ? L"文件"
                                    : tag == L"WSDirectoryPicker" ? L"文件夹"
                                                                  : L"拖放";
                RecordPath(source, e.value);
            }
            else if (e.action == L"cancel")
            {
                Notify(L"已取消，原有选择保持不变");
            }
            else if (e.action == L"clear")
            {
                Notify(L"已清空路径栏");
            }
            else if (e.action == L"invalid")
            {
                Notify(e.value);
            }
        };
    }

    auto table = Get<WSGridEx>(L"recentPaths");
    table->theme.tint = 0xffedf1ff;
    table->theme.line = 0xffdce4ef;
    table->changed = [this](const WSChange& e)
    {
        if (e.index >= 0 && e.index < int(recentPaths_.size()))
        {
            Get(L"pathDetail")->Refresh();
            Notify(recentPaths_[e.index].back());
        }
    };
    Get<WSRenderView>(L"pathDetail")->render = [this](NimCanvas& p, NimRect r)
    {
        const auto index = Get(L"recentPaths")->selected;
        p.Fill(r, WSGalleryArtwork::paper);
        if (index < 0 || index >= int(recentPaths_.size()))
        {
            p.Text(r.Inset(12, 0), L"点选记录查看完整路径", WSGalleryArtwork::muted, 13);
        }
        else
        {
            p.Paragraph(r.Inset(12, 9), recentPaths_[index].back(), WSGalleryArtwork::ink, 0);
        }
    };
    Get(L"pathActions")->changed = [this](const WSChange& e)
    {
        const auto table = Get<WSGridEx>(L"recentPaths");
        const int index = table->selected;
        if (e.index == 1)
        {
            recentPaths_.clear();
            table->SetRows({});
            Get(L"pathDetail")->Refresh();
            Notify(L"已清空本次选择记录，保留路径栏中的内容");
        }
        else if (index < 0 || index >= int(recentPaths_.size()))
        {
            Notify(L"请先选择一条记录");
        }
        else if (table->copy)
        {
            table->copy(recentPaths_[index].back());
            Notify(L"已复制完整路径");
        }
    };
}
