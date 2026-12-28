#include "WSGalleryData.h"
#include "WSGalleryArtwork.h"
#include "duilib/Portable/Renderer.h"

using WSArt = WSGalleryArtwork;

void WSGalleryData::Bind(WSLookup find)
{
    find_ = std::move(find);
    auto navigation = Get<WSSideNav>(L"navigation");
    navigation->theme = {0xff203552, WSArt::navy, 0xff28425d, 0xffdfebff, 0xffb1c1db, 0xff70edda,
                         0xff29446b, 0xffef7380,  0xffffbd58, 31,         14,         6};
    navigation->theme.row = 31;
    navigation->changed = [this](const WSChange& e)
    {
        Show(e.index);
    };
    // 内容容器也采用页面底色，让卡片之间的留白可见。
    Get(L"pages")->items = navigation->items;
    Get(L"pages")->theme.surface = WSArt::paper;
    Get(L"presentation")->theme.surface = WSArt::paper;
    Get(L"pages")->changed = [this](const WSChange& e)
    {
        if (e.action == L"select")
        {
            Show(e.index);
        }
    };
    Get(L"presentation")->changed = [this](const WSChange& e)
    {
        if (e.action == L"select")
        {
            SetMode(e.index ? (cpp_ ? 2 : 1) : 0);
        }
    };
    Get<WSRenderView>(L"brand")->render = WSArt::Brand;
    BindRenderer();
    BindCatalog();
    Get<WSRenderView>(L"cover")->render = WSArt::Cover;
    Get<WSRenderView>(L"heading")->render = [this](NimCanvas& p, NimRect r)
    {
        static const wchar_t* captions[] = {
            L"组合使用图表、滑块、取色器和进度环",
            L"比较不同图形，体验数据点选取、拖动和缩放",
            L"在同一工作区安排文档、可停靠面板和时间轴",
            L"搜索、排序、调整列宽和编辑数据",
            L"用范围、步进值和颜色控制实时绘制",
            L"编辑字段、筛选选项和选择日期范围",
            L"用不同入口控制同一幅预览图",
            L"观察任务进度、取消与恢复时的界面反馈",
            L"比较独立浏览与多图联动，查看自绘画布",
            L"用系统窗口选择文件和文件夹，或拖入已有路径",
            L"更换主题，体验常用按钮、命令和弹层",
            L"录入并校验不同格式的数据",
            L"查看记录选择、分层数据和属性编辑",
            L"调整面板布局或编辑节点与连线",
            L"浏览和筛选矢量图标",
            L"编辑多行文本、比较修改前后的差异，浏览文件和分页报告",
            L"移动任务、拖动时间标尺或在缩略图上切换可见区间",
        };
        static_assert(std::size(captions) == Schedule + 1);
        p.Fill(r, WSArt::paper);
        p.Text({r.x, r.y, r.w, 36}, Get(L"navigation")->items.at(page_), WSArt::ink, 24, 0, true);
        p.Text({r.x, r.y + 36, r.w, 24}, captions[page_], WSArt::muted, 13);
    };
    Get<WSRenderView>(L"event")->render = [this](NimCanvas& p, NimRect r)
    {
        p.Fill(r, WSArt::white);
        WSArt::Circle(p, r.x + 18, r.y + r.h / 2, 4, 0xff16a594);
        p.Text({r.x + 32, r.y, 74, r.h}, L"交互反馈", WSArt::ink, 13, 0, true);
        p.Fill({r.x + 105, r.y + 11, 1, r.h - 22}, 0xffd6dfeb);
        p.Text({r.x + 122, r.y, r.w - 136, r.h}, event_, WSArt::muted, 13);
    };
    Get(L"viewMode")->changed = [this](const WSChange& e)
    {
        SetMode(e.index);
    };
    auto source = Get<WSRenderView>(L"source");
    source->render = [this](NimCanvas& p, NimRect r)
    {
        DrawCode(p, r);
    };
    source->input = [this](const WSInput& e)
    {
        if ((e.Click() && copyArea_.Has(e.x, e.y)) || e.key == WSInput::Key::Copy ||
            e.key == WSInput::Key::Enter)
        {
            CopyCode();
        }
        return true;
    };
    BindCharts();
    BindInputs();
    BindTable();
    BindFiles();
    BindWorkspace();
    BindFeedback();
    BindImages();
    BindExtensions();
    BindDocuments();
    BindSchedule();
}

// 两端共用选择逻辑。没有编入 Skia 时只展示平台自身的绘制方式。
void WSGalleryData::BindRenderer()
{
    using Backend = WSRenderer::Backend;
    Get<WSRenderView>(L"platform")->render = WSArt::Platform;
    auto selector = Get<WSSegmented>(L"renderer");
    std::vector<Backend> backends;
    selector->items.clear();
    for (const auto backend : {Backend::Skia, Backend::GdiPlus, Backend::Cairo})
    {
        if (!WSRenderer::Available(backend))
        {
            continue;
        }
        backends.push_back(backend);
        selector->items.push_back(backend == Backend::Skia      ? L"Skia"
                                  : backend == Backend::GdiPlus ? L"GDI+"
                                                                : L"Cairo");
    }
    // 以实际后端回填选中项，失败时也不让按钮状态和画面脱节。
    const auto currentIndex = [backends]
    {
        const auto it = std::find(backends.begin(), backends.end(), WSRenderer::Current());
        return it == backends.end() ? -1 : int(it - backends.begin());
    };
    selector->selected = currentIndex();
    selector->changed = [this, backends, currentIndex](const WSChange& e)
    {
        if (e.action != L"command" || e.index < 0 || e.index >= int(backends.size()))
        {
            return;
        }
        const bool accepted = WSRenderer::SetBackend(backends[e.index]);
        auto control = Get<WSSegmented>(L"renderer");
        control->selected = currentIndex();
        control->Refresh();
        if (control->selected < 0)
        {
            return Notify(L"当前绘制后端不可用");
        }
        const auto& name = control->items[control->selected];
        Notify(accepted ? L"当前渲染器    " + name : L"切换未成功，继续使用    " + name);
    };
}

void WSGalleryData::Show(int page)
{
    auto nav = Get<WSSideNav>(L"navigation");
    if (page < 0 || page >= int(nav->items.size()))
    {
        return;
    }
    if (page == Documents)
    {
        auto files = Get<WSFileExplorer>(L"explorer");
        if (files->Directory().empty())
        {
            files->Open(L".");
        }
    }
    page_ = page;
    nav->selected = page;
    nav->Refresh();
    Get<WSMdiArea>(L"pages")->Reopen(page);
    PrepareExamples();
    Get(L"heading")->Refresh();
    Get(L"source")->Refresh();
    Notify(L"当前分类    " + nav->items[page]);
}

void WSGalleryData::Notify(std::wstring message)
{
    event_ = std::move(message);
    Get(L"event")->Refresh();
}

// 两种代码视图共用同一块画布。回到交互页时保留图表、表格和表单的状态。
void WSGalleryData::SetMode(int mode)
{
    if (mode < 0 || mode > 2)
    {
        return;
    }
    if (mode != 0)
    {
        cpp_ = mode == 2;
    }
    auto selector = Get(L"viewMode");
    selector->selected = mode;
    selector->Refresh();
    Get<WSMdiArea>(L"presentation")->Reopen(mode == 0 ? 0 : 1);
    Get(L"source")->Refresh();
    PrepareExamples();
    Notify(mode == 0 ? L"已返回交互示例，之前的设置已保留"
           : cpp_    ? L"C++ 片段与同页 XML 使用相同的控件名称"
                     : L"复制 XML 片段后，可切换到 C++ 查看事件绑定");
}

void WSGalleryData::CopyCode()
{
    const auto copy = Get(L"source")->copy;
    if (!copy)
    {
        return;
    }
    copy(Example());
    Notify(cpp_ ? L"已复制 C++ 片段" : L"已复制 XML 片段");
}
