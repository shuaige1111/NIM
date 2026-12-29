#include "WSGalleryData.h"
#include "WSGalleryArtwork.h"

// 控件名和检索词来自控件注册信息，示例只负责把分类映射到页面。
void WSGalleryData::BindCatalog()
{
    struct WSItem
    {
        std::wstring label;
        WSPage page;
    };
    static const auto controls = []
    {
        const std::map<std::wstring, WSPage> pages = {
            {L"Overview", Overview}, {L"Charts", Charts}, {L"Workspace", Workspace}, {L"Tables", Tables},
            {L"Values", Values},     {L"Inputs", Inputs}, {L"Commands", Commands},   {L"Feedback", Feedback},
            {L"Images", Images},     {L"Files", Files},   {L"Styles", Styles},       {L"Forms", Forms},
            {L"Models", Models},     {L"Nodes", Nodes},   {L"Icons", Icons},         {L"Documents", Documents},
            {L"Schedule", Schedule}};
        std::vector<WSItem> result;
        for (const auto& tag : WSWidget::Tags())
        {
            const auto* info = WSMetadata::Find(tag);
            auto page = pages.find(info->category);
            auto label = tag + L"  " + info->label;
            if (info->keywords != info->label)
            {
                label += L" " + info->keywords;
            }
            result.push_back({std::move(label), page == pages.end() ? Overview : page->second});
        }
        std::stable_sort(result.begin(), result.end(),
                         [](const WSItem& a, const WSItem& b)
                         {
                             return a.page < b.page;
                         });
        return result;
    }();

    auto catalog = Get<WSMdiArea>(L"catalog");
    auto selector = Get<WSSegmented>(L"catalogMode");
    auto lookup = Get<WSCommandPalette>(L"lookup");
    std::wstring names;
    for (const auto& entry : controls)
    {
        if (!names.empty())
        {
            names += L'|';
        }
        names += entry.label;
    }
    lookup->Set(L"items", names);
    const auto theme = Get(L"navigation")->theme;
    catalog->theme = selector->theme = lookup->theme = theme;
    lookup->theme.font = 12;
    lookup->theme.row = 34;
    selector->theme.font = 13;
    selector->changed = [this](const WSChange& e)
    {
        Get<WSMdiArea>(L"catalog")->Reopen(e.index);
        Get(L"rail")->Refresh();
        Notify(e.index ? L"输入控件名，用方向键选择，按回车打开示例" : L"选择分类或切换到查找控件");
    };
    catalog->changed = [this](const WSChange& e)
    {
        if (e.action == L"select")
        {
            Get(L"catalogMode")->selected = e.index;
            Get(L"catalogMode")->Refresh();
            Get(L"rail")->Refresh();
        }
    };
    Get<WSRenderView>(L"rail")->render = [this](NimCanvas& p, NimRect r)
    {
        WSGalleryArtwork::Rail(p, r, Get(L"catalogMode")->selected == 1);
    };
    lookup->changed = [this](const WSChange& e)
    {
        if (e.action != L"command" || e.index < 0 || e.index >= int(std::size(controls)))
        {
            return;
        }
        const auto& item = controls[e.index];
        Show(item.page);
        if (Get(L"viewMode")->selected != 0)
        {
            SetMode(0);
        }
        Notify(std::wstring(item.label) + L"    /    " + Get(L"navigation")->items[item.page]);
    };
}
