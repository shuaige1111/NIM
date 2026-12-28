#include "WSGalleryData.h"
#include "WSGalleryArtwork.h"

// 目录由示例维护，控件库只负责命令筛选、键盘移动以及返回原始序号。
void WSGalleryData::BindCatalog()
{
    struct WSItem
    {
        const wchar_t* label;
        WSPage page;
    };
    static const WSItem controls[] = {
        {L"WSSideNav  侧边导航", Overview},
        {L"WSSegmented  分段选择", Overview},
        {L"WSChart  图表 折线 柱状 饼图 散点 热力", Charts},
        {L"WSSwitch  开关", Charts},
        {L"WSMdiArea  多文档", Workspace},
        {L"WSDockWidget  停靠面板", Workspace},
        {L"WSSplitter  分隔条", Workspace},
        {L"WSToolBox  工具箱", Workspace},
        {L"WSRibbonBar  功能区", Workspace},
        {L"WSStatusBar  状态栏", Workspace},
        {L"WSLegend  图例", Workspace},
        {L"WSLayerTree  图层树", Workspace},
        {L"WSPropertyGrid  属性表", Workspace},
        {L"WSTimeline  时间轴", Workspace},
        {L"WSGridEx  可编辑表格", Tables},
        {L"WSLogView  日志", Tables},
        {L"WSSearchBox  搜索框", Tables},
        {L"WSSlider  滑块", Values},
        {L"WSRangeSlider  范围滑块", Values},
        {L"WSAdjustSlider  微调滑块", Values},
        {L"WSSpinBox  数值步进", Values},
        {L"WSColorPicker  取色器", Values},
        {L"WSColorRamp  色带", Values},
        {L"WSClearEdit  输入框", Inputs},
        {L"WSMultiSelect  多选", Inputs},
        {L"WSTagEdit  标签编辑", Inputs},
        {L"WSExpressionEdit  表达式", Inputs},
        {L"WSCommandPalette  命令面板", Inputs},
        {L"WSDateRangePicker  日期范围", Inputs},
        {L"WSTimePicker  时间选择", Inputs},
        {L"WSBreadcrumb  面包屑", Commands},
        {L"WSSteps  步骤条", Commands},
        {L"WSFloatingToolbar  浮动工具栏", Commands},
        {L"WSContextMenu  菜单", Commands},
        {L"WSTabBar  页签", Commands},
        {L"WSTaskProgress  任务进度", Feedback},
        {L"WSToast  消息提示", Feedback},
        {L"WSSpinner  等待动画", Feedback},
        {L"WSEmptyState  空状态", Feedback},
        {L"WSStatistic  统计值", Feedback},
        {L"WSGauge  仪表盘", Feedback},
        {L"WSProgressRing  进度环", Feedback},
        {L"WSSparkline  趋势线", Feedback},
        {L"WSNotificationCenter  通知中心", Feedback},
        {L"WSImageViewer  图片查看", Images},
        {L"WSImageGallery  多图联动", Images},
        {L"WSRenderView  自绘视口", Images},
        {L"WSFilePicker  文件选择", Files},
        {L"WSDirectoryPicker  目录选择 文件夹", Files},
        {L"WSFileDrop  文件拖放", Files},
        {L"WSButton 按钮", Styles},
        {L"WSIconButton 图标按钮", Styles},
        {L"WSSplitButton 分裂按钮", Styles},
        {L"WSToggleButton 切换按钮", Styles},
        {L"WSButtonGroup 按钮组", Styles},
        {L"WSMenuBar 菜单栏", Styles},
        {L"WSHyperlink 超链接", Styles},
        {L"WSBadge 徽标", Styles},
        {L"WSAvatar 头像", Styles},
        {L"WSCard 卡片", Styles},
        {L"WSDivider 分隔线", Styles},
        {L"WSExpander 展开", Styles},
        {L"WSSkeleton 骨架", Styles},
        {L"WSRating 评分", Styles},
        {L"WSPopup 弹层", Styles},
        {L"WSMessageBox 确认框", Styles},
        {L"WSDialog 对话框", Styles},
        {L"WSPopover 气泡", Styles},
        {L"WSTeachingTip 引导", Styles},
        {L"WSLoading 加载", Styles},
        {L"WSDrawer 抽屉", Styles},
        {L"WSInfoBar 提示条", Styles},
        {L"WSToolTip 提示", Styles},
        {L"WSForm 表单", Forms},
        {L"WSFormItem 表单行", Forms},
        {L"WSAutoComplete 自动补全", Forms},
        {L"WSCascader 级联", Forms},
        {L"WSTreeSelect 树形选择", Forms},
        {L"WSMaskedEdit 格式输入", Forms},
        {L"WSUnitEdit 单位", Forms},
        {L"WSHotkeyEdit 快捷键", Forms},
        {L"WSIPAddressEdit 地址", Forms},
        {L"WSCalendar 日历", Forms},
        {L"WSTreeGrid 树表", Models},
        {L"WSNodeEditor 节点编辑", Nodes},
        {L"WSDockManager 停靠", Nodes},
        {L"WSCanvasEditor 画布", Nodes},
        {L"WSIcon 矢量图标", Icons},
        {L"WSCodeEditor 代码编辑", Documents},
        {L"WSDiffViewer 文本比较", Documents},
        {L"WSReportViewer 分页报告", Documents},
        {L"WSFileExplorer 文件浏览器", Documents},
        {L"WSGanttChart 甘特图 任务", Schedule},
        {L"WSMinimap 缩略图 视野", Schedule},
        {L"WSRuler 标尺", Schedule},
    };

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
