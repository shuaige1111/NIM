#include "WSControls.h"
#include <mutex>
#include <sstream>

// 每条注册同时声明工厂、默认尺寸、设计时示例和交互信息，工具直接读取同一份定义。
class WSRegistry::Builtins final
{
  public:
    using Entry = WSRegistry::Registration;
    template <class T>
    static Entry Define(const wchar_t* type, WSControlInfo info, const wchar_t* category,
                        const wchar_t* keywords, const wchar_t* events, bool container, bool tabStop)
    {
        info.tag = type;
        info.category = category;
        info.keywords = keywords;
        info.container = container;
        info.tabStop = tabStop;
        WSMetadata::Describe(info, events);
        return {std::move(info), []() -> std::shared_ptr<WSWidget>
                {
                    return std::make_shared<T>();
                }};
    }

    static const std::vector<Entry>& Entries()
    {
        static const std::vector<Entry> entries = {
            Define<WSIcon>(
                L"WSIcon",
                {L"图标", 56, 56, L"icon,size,color,weight,filled", {{L"icon", L"star"}, {L"size", L"30"}}},
                L"Icons", L"矢量图标", L"", false, false),
            Define<WSSlider>(
                L"WSSlider",
                {L"滑块", 282, 42, L"value,min,max,step,precision,unit,ticks,showvalue", {{L"value", L"40"}}},
                L"Values", L"滑块", L"preview,commit,reset,cancel", false, true),
            Define<WSRangeSlider>(L"WSRangeSlider",
                                  {L"范围滑块",
                                   350,
                                   44,
                                   L"lower,upper,min,max,step,mingap,unit,precision,ticks,showvalue",
                                   {{L"lower", L"20"}, {L"upper", L"75"}}},
                                  L"Values", L"范围滑块", L"preview,commit,reset,cancel", false, true),
            Define<WSAdjustSlider>(L"WSAdjustSlider",
                                   {L"微调滑块",
                                    310,
                                    42,
                                    L"min,max,step,precision,showvalue",
                                    {{L"min", L"-1"}, {L"max", L"1"}, {L"step", L"0.01"}}},
                                   L"Values", L"微调滑块", L"preview,commit,reset,cancel", false, true),
            Define<WSSpinBox>(L"WSSpinBox",
                              {L"数字输入",
                               150,
                               38,
                               L"value,buttonlayout,min,max,step,precision,unit",
                               {{L"value", L"10"}, {L"buttonlayout", L"sides"}}},
                              L"Values", L"数值步进", L"commit,invalid", false, true),
            Define<WSTimeline>(L"WSTimeline",
                               {L"时间轴",
                                405,
                                44,
                                L"value,min,max,step,interval,showvalue,items",
                                {{L"value", L"12"}, {L"interval", L"100"}}},
                               L"Workspace", L"时间轴", L"preview,commit,play,pause,frame,reset,cancel", false,
                               true),
            Define<WSMdiArea>(L"WSMdiArea",
                              {L"多文档区",
                               415,
                               232,
                               L"items,layout,index,showtabs,closable,ratios,direction,doublelayout",
                               {{L"items", L"文档一|文档二"}, {L"layout", L"tabs"}}},
                              L"Workspace", L"多文档", L"select,layout,close", true, true),
            Define<WSDockWidget>(L"WSDockWidget",
                                 {L"停靠面板", 325, 194, L"text,collapsed,floating", {{L"text", L"工具面板"}}},
                                 L"Workspace", L"停靠面板", L"layout", true, true),
            Define<WSSplitter>(L"WSSplitter",
                               {L"分隔容器", 344, 185, L"direction,ratios,layout", {{L"ratios", L"0.5"}}},
                               L"Workspace", L"分隔条", L"layout", true, true),
            Define<WSToolBox>(
                L"WSToolBox",
                {L"工具箱", 260, 200, L"items,index,collapsed,collapsible", {{L"items", L"常规|高级"}}},
                L"Workspace", L"工具箱", L"select,layout,close", true, true),
            Define<WSTabBar>(L"WSTabBar",
                             {L"页签栏",
                              320,
                              38,
                              L"items,index,columns,closable,showtabs",
                              {{L"items", L"页面一|页面二|页面三"}}},
                             L"Commands", L"页签", L"select,layout,close", true, true),
            Define<WSRibbonBar>(L"WSRibbonBar",
                                {L"功能区",
                                 410,
                                 105,
                                 L"categories,groups,page,icons,sections,sectionwidths,pagecaption",
                                 {{L"categories", L"开始|视图"}, {L"groups", L"新建|打开|保存;放大|缩小"}}},
                                L"Workspace", L"功能区", L"command,page", true, true),
            Define<WSStatusBar>(L"WSStatusBar",
                                {L"状态栏", 342, 38, L"items,icons,index", {{L"items", L"就绪|正常|100%"}}},
                                L"Workspace", L"状态栏", L"command", false, true),
            Define<WSSegmented>(
                L"WSSegmented",
                {L"分段选择", 250, 38, L"items,index,appearance,direction", {{L"items", L"选项一|选项二"}}},
                L"Overview", L"分段选择", L"command", false, true),
            Define<WSBreadcrumb>(L"WSBreadcrumb",
                                 {L"面包屑", 296, 38, L"items,index,icons", {{L"items", L"首页|目录|详情"}}},
                                 L"Commands", L"面包屑", L"command", false, true),
            Define<WSSideNav>(L"WSSideNav",
                              {L"侧边导航", 214, 168, L"items,icons,index", {{L"items", L"首页|文档|设置"}}},
                              L"Overview", L"侧边导航", L"command", false, true),
            Define<WSSteps>(L"WSSteps",
                            {L"步骤",
                             333,
                             40,
                             L"items,index,direction,colors",
                             {{L"items", L"填写|确认|完成"}, {L"index", L"1"}}},
                            L"Commands", L"步骤条", L"command", false, true),
            Define<WSFloatingToolbar>(
                L"WSFloatingToolbar",
                {L"浮动工具栏", 260, 38, L"items,icons,direction,index", {{L"items", L"选择|移动|旋转"}}},
                L"Commands", L"浮动工具栏", L"command", false, true),
            Define<WSContextMenu>(
                L"WSContextMenu",
                {L"右键菜单", 180, 138, L"items,icons,index", {{L"items", L"复制|粘贴|删除"}}}, L"Commands",
                L"菜单", L"command", false, true),
            Define<WSSwitch>(
                L"WSSwitch",
                {L"开关", 168, 38, L"text,checked", {{L"text", L"自动更新"}, {L"checked", L"true"}}}, L"Charts",
                L"开关", L"change", false, true),
            Define<WSLegend>(L"WSLegend",
                             {L"图例",
                              296,
                              40,
                              L"items,colors,direction",
                              {{L"items", L"系列A|系列B"}, {L"colors", L"#465FD2|#14B8A6"}}},
                             L"Workspace", L"图例", L"command", false, true),
            Define<WSGridEx>(L"WSGridEx",
                             {L"表格",
                              400,
                              200,
                              L"items,widths,rows,headers,editable,frozen,frozenrows,cellselection,showheader,"
                              L"rowlines,frame,"
                              L"emptytext",
                              {{L"items", L"名称|状态|数量"},
                               {L"widths", L"150|120|110"},
                               {L"rows", L"记录A|就绪|1;记录B|完成|2"},
                               {L"editable", L"true"}}},
                             L"Tables", L"可编辑表格", L"select,context,header,sort,filter,edit,paste,invalid",
                             false, true),
            Define<WSPropertyGrid>(
                L"WSPropertyGrid",
                {L"属性表",
                 320,
                 170,
                 L"items,widths,rows,editable,showheader,rowlines,frame",
                 {{L"items", L"属性|值"}, {L"rows", L"标题|窗口;宽度|320"}, {L"editable", L"true"}}},
                L"Workspace", L"属性表", L"select,context,header,sort,filter,edit,paste,invalid", false, true),
            Define<WSLayerTree>(L"WSLayerTree",
                                {L"图层树",
                                 308,
                                 180,
                                 L"items,widths,rows,showheader,frame",
                                 {{L"items", L"图层"}, {L"rows", L"默认图层;>底图;>标记"}}},
                                L"Workspace", L"图层树",
                                L"select,context,header,sort,filter,edit,paste,invalid,fold,hidden,lock", false,
                                true),
            Define<WSLogView>(L"WSLogView",
                              {L"日志列表",
                               362,
                               174,
                               L"items,widths,rows,showheader,rowlines,emptytext",
                               {{L"items", L"级别|消息"},
                                {L"widths", L"90|260"},
                                {L"rows", L"INFO|启动完成;WARN|请检查配置"}}},
                              L"Tables", L"日志", L"select,context,header,sort,filter,edit,paste,invalid",
                              false, true),
            Define<WSNotificationCenter>(L"WSNotificationCenter",
                                         {L"通知中心",
                                          305,
                                          150,
                                          L"items,rows,widths,showheader,emptytext",
                                          {{L"items", L"通知"}, {L"rows", L"更新成功;收到新消息"}}},
                                         L"Feedback", L"通知中心",
                                         L"select,context,header,sort,filter,edit,paste,invalid", false, true),
            Define<WSSearchBox>(
                L"WSSearchBox",
                {L"搜索框", 242, 38, L"placeholder,text,maxlength,required", {{L"placeholder", L"搜索关键词"}}},
                L"Tables", L"搜索框", L"input,search,invalid", false, true),
            Define<WSClearEdit>(
                L"WSClearEdit",
                {L"文本框", 242, 38, L"text,placeholder,maxlength,required", {{L"placeholder", L"请输入文字"}}},
                L"Inputs", L"输入框", L"input,commit,invalid", false, true),
            Define<WSMultiSelect>(L"WSMultiSelect",
                                  {L"多选列表",
                                   236,
                                   168,
                                   L"items,checked,placeholder,maxlength",
                                   {{L"items", L"选项A|选项B|选项C"}, {L"checked", L"选项A"}}},
                                  L"Inputs", L"多选", L"input,check,uncheck,invalid", false, true),
            Define<WSTagEdit>(L"WSTagEdit",
                              {L"标签输入",
                               242,
                               168,
                               L"items,text,placeholder,maxlength",
                               {{L"items", L"标签A|标签B"}, {L"placeholder", L"输入标签"}}},
                              L"Inputs", L"标签编辑", L"input,add,remove,invalid", false, true),
            Define<WSExpressionEdit>(L"WSExpressionEdit",
                                     {L"表达式",
                                      264,
                                      168,
                                      L"text,items,placeholder,maxlength",
                                      {{L"text", L"(A+B)"}, {L"items", L"A|B|C"}}},
                                     L"Inputs", L"表达式", L"input,commit,invalid", false, true),
            Define<WSCommandPalette>(L"WSCommandPalette",
                                     {L"命令面板",
                                      262,
                                      196,
                                      L"items,placeholder,maxlength",
                                      {{L"items", L"新建|打开|保存|关闭"}, {L"placeholder", L"查找命令"}}},
                                     L"Inputs", L"命令面板", L"input,command", false, true),
            Define<WSDateRangePicker>(
                L"WSDateRangePicker",
                {L"日期区间", 306, 310, L"text,placeholder,required", {{L"text", L"2026-01-01 2026-01-07"}}},
                L"Inputs", L"日期范围", L"input,commit,invalid,preview", false, true),
            Define<WSTimePicker>(
                L"WSTimePicker",
                {L"时间选择", 202, 115, L"text,placeholder,required", {{L"text", L"09:30:00"}}}, L"Inputs",
                L"时间选择", L"input,commit,invalid", false, true),
            Define<WSImageViewer>(L"WSImageViewer",
                                  {L"图片查看器", 334, 204, L"text", {{L"text", L"图片预览"}}}, L"Images",
                                  L"图片查看", L"select,zoom,reset,pan", false, true),
            Define<WSImageGallery>(
                L"WSImageGallery",
                {L"多图查看", 380, 220, L"text,columns,linked", {{L"columns", L"2"}, {L"linked", L"true"}}},
                L"Images", L"多图联动", L"select,zoom,reset,pan", false, true),
            Define<WSRenderView>(L"WSRenderView",
                                 {L"自绘视口", 330, 210, L"text,pointerbuttons", {{L"text", L"自绘视口"}}},
                                 L"Images", L"自绘视口", L"select,zoom,reset,pan", false, true),
            Define<WSTaskProgress>(L"WSTaskProgress",
                                   {L"任务进度",
                                    280,
                                    55,
                                    L"text,value,min,max,failed",
                                    {{L"text", L"加载进度"}, {L"value", L"45"}}},
                                   L"Feedback", L"任务进度", L"cancel,retry", false, true),
            Define<WSToast>(L"WSToast",
                            {L"消息提示",
                             256,
                             40,
                             L"text,duration,failed",
                             {{L"text", L"保存成功"}, {L"duration", L"3200"}}},
                            L"Feedback", L"消息提示", L"dismiss", false, true),
            Define<WSSpinner>(L"WSSpinner", {L"等待动画", 56, 56, L"failed", {}}, L"Feedback", L"等待动画", L"",
                              false, false),
            Define<WSEmptyState>(L"WSEmptyState", {L"空状态", 240, 114, L"text", {{L"text", L"暂无记录"}}},
                                 L"Feedback", L"空状态", L"action", false, true),
            Define<WSStatistic>(L"WSStatistic",
                                {L"统计数字",
                                 200,
                                 78,
                                 L"text,value,precision,unit,failed",
                                 {{L"text", L"总计"}, {L"value", L"128"}, {L"unit", L"项"}}},
                                L"Feedback", L"统计值", L"", false, false),
            Define<WSGauge>(
                L"WSGauge",
                {L"仪表盘", 202, 150, L"value,min,max,unit,failed", {{L"value", L"58"}, {L"unit", L"%"}}},
                L"Feedback", L"仪表盘", L"", false, false),
            Define<WSProgressRing>(L"WSProgressRing",
                                   {L"进度环", 128, 128, L"value,min,max,failed", {{L"value", L"64"}}},
                                   L"Feedback", L"进度环", L"", false, false),
            Define<WSSparkline>(L"WSSparkline",
                                {L"迷你趋势图", 222, 75, L"data,failed", {{L"data", L"5,2,4,7,5,9"}}},
                                L"Feedback", L"趋势线", L"", false, false),
            Define<WSColorPicker>(L"WSColorPicker",
                                  {L"颜色选择", 295, 198, L"value,colors,position", {{L"value", L"#465FD2"}}},
                                  L"Values", L"取色器", L"preview,commit", false, true),
            Define<WSColorRamp>(L"WSColorRamp",
                                {L"色带",
                                 272,
                                 55,
                                 L"colors,position",
                                 {{L"colors", L"#465FD2|#14B8A6|#F2BA52"}, {L"position", L"0.5"}}},
                                L"Values", L"色带", L"preview,commit", false, true),
            Define<WSFilePicker>(L"WSFilePicker",
                                 {L"文件选择",
                                  328,
                                  42,
                                  L"button,title,placeholder,path,extensions,mode,showhidden,value",
                                  {{L"button", L"浏览"}}},
                                 L"Files", L"文件选择", L"select,pick,navigate,invalid,cancel,clear", false,
                                 true),
            Define<WSDirectoryPicker>(L"WSDirectoryPicker",
                                      {L"文件夹选择",
                                       330,
                                       42,
                                       L"button,title,placeholder,path,showhidden,value",
                                       {{L"button", L"选择目录"}}},
                                      L"Files", L"目录选择 文件夹",
                                      L"select,pick,navigate,invalid,cancel,clear", false, true),
            Define<WSFileDrop>(L"WSFileDrop",
                               {L"文件拖放", 284, 106, L"text,extensions", {{L"text", L"拖入文件"}}}, L"Files",
                               L"文件拖放", L"pick,invalid", false, true),
            Define<WSButton>(L"WSButton",
                             {L"按钮",
                              138,
                              38,
                              L"text,icon,appearance,command,radius",
                              {{L"text", L"按钮"}, {L"appearance", L"primary"}}},
                             L"Styles", L"按钮", L"command", false, true),
            Define<WSIconButton>(
                L"WSIconButton",
                {L"图标按钮", 44, 40, L"icon,text,appearance,command,radius", {{L"icon", L"plus"}}}, L"Styles",
                L"图标按钮", L"command", false, true),
            Define<WSToggleButton>(L"WSToggleButton",
                                   {L"切换按钮",
                                    140,
                                    38,
                                    L"text,checked,icon,appearance,radius",
                                    {{L"text", L"切换"}, {L"checked", L"true"}}},
                                   L"Styles", L"切换按钮", L"change", false, true),
            Define<WSSplitButton>(L"WSSplitButton",
                                  {L"分裂按钮",
                                   170,
                                   40,
                                   L"text,items,icon,popupwidth,command,appearance",
                                   {{L"text", L"新建"}, {L"items", L"文档|表格|图表"}}},
                                  L"Styles", L"分裂按钮", L"command,cancel", false, true),
            Define<WSButtonGroup>(
                L"WSButtonGroup",
                {L"按钮组", 270, 40, L"items,index,radius", {{L"items", L"左对齐|居中|右对齐"}}}, L"Styles",
                L"按钮组", L"command", false, true),
            Define<WSMenuBar>(
                L"WSMenuBar",
                {L"菜单栏",
                 320,
                 38,
                 L"items,groups,index,popupwidth",
                 {{L"items", L"文件|编辑|视图"}, {L"groups", L"新建|打开|另存为;复制|粘贴;放大|缩小"}}},
                L"Styles", L"菜单栏", L"command,cancel", false, true),
            Define<WSHyperlink>(L"WSHyperlink",
                                {L"超链接", 140, 38, L"text,command,icon", {{L"text", L"访问链接"}}}, L"Styles",
                                L"超链接", L"command", false, true),
            Define<WSRating>(L"WSRating", {L"评分", 176, 34, L"value,max", {{L"value", L"3"}, {L"max", L"5"}}},
                             L"Styles", L"评分", L"change", false, true),
            Define<WSPopup>(L"WSPopup",
                            {L"弹出菜单",
                             152,
                             40,
                             L"text,title,items,popupwidth,icon",
                             {{L"text", L"操作"}, {L"items", L"修改|复制|删除"}}},
                            L"Styles", L"弹层", L"command,cancel", false, true),
            Define<WSMessageBox>(
                L"WSMessageBox",
                {L"消息框",
                 152,
                 40,
                 L"text,title,items,popupwidth",
                 {{L"text", L"确认操作"}, {L"title", L"确认继续吗？"}, {L"items", L"确定|取消"}}},
                L"Styles", L"确认框", L"command,cancel", false, true),
            Define<WSDialog>(
                L"WSDialog",
                {L"对话框",
                 152,
                 40,
                 L"text,title,items,popupwidth,icon",
                 {{L"text", L"打开对话框"}, {L"title", L"选择一个操作"}, {L"items", L"确定|取消"}}},
                L"Styles", L"对话框", L"command,cancel", false, true),
            Define<WSPopover>(L"WSPopover",
                              {L"气泡面板",
                               150,
                               40,
                               L"text,title,items,popupwidth",
                               {{L"text", L"查看更多"}, {L"title", L"更多操作"}, {L"items", L"详情|关闭"}}},
                              L"Styles", L"气泡", L"command,cancel", false, true),
            Define<WSTeachingTip>(
                L"WSTeachingTip",
                {L"引导提示",
                 150,
                 40,
                 L"text,title,items,popupwidth",
                 {{L"text", L"使用说明"}, {L"title", L"拖入控件开始设计"}, {L"items", L"知道了"}}},
                L"Styles", L"引导", L"command,cancel", false, true),
            Define<WSBadge>(L"WSBadge", {L"徽标", 74, 36, L"text", {{L"text", L"12"}}}, L"Styles", L"徽标", L"",
                            false, false),
            Define<WSAvatar>(L"WSAvatar", {L"头像", 60, 60, L"text", {{L"text", L"WS"}}}, L"Styles", L"头像",
                             L"", false, false),
            Define<WSCard>(L"WSCard", {L"卡片", 330, 186, L"text", {{L"text", L"卡片标题"}}}, L"Styles",
                           L"卡片", L"", true, false),
            Define<WSDivider>(L"WSDivider", {L"分隔线", 280, 30, L"text,direction", {{L"text", L"分组"}}},
                              L"Styles", L"分隔线", L"", false, false),
            Define<WSExpander>(
                L"WSExpander",
                {L"折叠面板", 312, 162, L"text,expanded", {{L"text", L"展开内容"}, {L"expanded", L"true"}}},
                L"Styles", L"展开", L"change", true, true),
            Define<WSSkeleton>(L"WSSkeleton", {L"骨架屏", 260, 118, L"active", {{L"active", L"true"}}},
                               L"Styles", L"骨架", L"", false, false),
            Define<WSFormItem>(L"WSFormItem",
                               {L"表单项",
                                315,
                                64,
                                L"text,labelwidth,required,error",
                                {{L"text", L"姓名"}, {L"labelwidth", L"88"}}},
                               L"Forms", L"表单行", L"", true, false),
            Define<WSDrawer>(L"WSDrawer",
                             {L"抽屉",
                              368,
                              210,
                              L"text,expanded,panelwidth,side",
                              {{L"text", L"侧栏"}, {L"expanded", L"true"}, {L"panelwidth", L"220"}}},
                             L"Styles", L"抽屉", L"change", true, true),
            Define<WSInfoBar>(L"WSInfoBar", {L"信息栏", 280, 42, L"text,expanded", {{L"text", L"操作完成"}}},
                              L"Styles", L"提示条", L"change", false, true),
            Define<WSLoading>(L"WSLoading", {L"加载遮罩", 240, 104, L"text,active", {{L"text", L"正在加载"}}},
                              L"Styles", L"加载", L"", false, false),
            Define<WSToolTip>(L"WSToolTip", {L"提示文字", 260, 40, L"text,expanded", {{L"text", L"使用提示"}}},
                              L"Styles", L"提示", L"", false, false),
            Define<WSAutoComplete>(L"WSAutoComplete",
                                   {L"自动补全",
                                    245,
                                    38,
                                    L"items,text,placeholder,required,maxlength",
                                    {{L"items", L"上海|南京|广州"}, {L"placeholder", L"输入城市"}}},
                                   L"Forms", L"自动补全", L"select,input,commit,invalid", false, true),
            Define<WSTreeSelect>(L"WSTreeSelect",
                                 {L"树形选择",
                                  245,
                                  38,
                                  L"items,text,placeholder,required",
                                  {{L"items", L"素材|素材/图片|素材/文档"}, {L"placeholder", L"选择目录"}}},
                                 L"Forms", L"树形选择", L"select", false, true),
            Define<WSCascader>(L"WSCascader",
                               {L"级联选择",
                                245,
                                38,
                                L"items,text,placeholder,required",
                                {{L"items", L"浙江/杭州|江苏/南京"}, {L"placeholder", L"选择地区"}}},
                               L"Forms", L"级联", L"select", false, true),
            Define<WSMaskedEdit>(L"WSMaskedEdit",
                                 {L"掩码输入",
                                  220,
                                  38,
                                  L"mask,text,placeholder,required",
                                  {{L"mask", L"###-####"}, {L"placeholder", L"000-0000"}}},
                                 L"Forms", L"格式输入", L"input,commit,invalid", false, true),
            Define<WSIPAddressEdit>(
                L"WSIPAddressEdit",
                {L"地址输入", 225, 38, L"text,required,placeholder", {{L"text", L"127.0.0.1"}}}, L"Forms",
                L"地址", L"input,commit,invalid", false, true),
            Define<WSHotkeyEdit>(
                L"WSHotkeyEdit",
                {L"快捷键输入", 220, 38, L"text,placeholder,required", {{L"placeholder", L"按下快捷键"}}},
                L"Forms", L"快捷键", L"input,commit,invalid", false, true),
            Define<WSUnitEdit>(L"WSUnitEdit",
                               {L"单位输入",
                                200,
                                38,
                                L"text,unit,min,max,required,placeholder",
                                {{L"text", L"20"}, {L"unit", L"mm"}}},
                               L"Forms", L"单位", L"input,commit,invalid", false, true),
            Define<WSCalendar>(L"WSCalendar",
                               {L"日历", 294, 310, L"text,placeholder,required", {{L"text", L"2026-01-01"}}},
                               L"Forms", L"日历", L"input,commit,invalid", false, true),
            Define<WSForm>(L"WSForm", {L"表单容器", 330, 208, L"text", {{L"text", L"表单"}}}, L"Forms", L"表单",
                           L"submit,invalid", true, false),
            Define<WSTreeGrid>(
                L"WSTreeGrid",
                {L"树形表格",
                 380,
                 210,
                 L"items,widths,rows,headers,editable,frozen,showheader,rowlines,frame,emptytext",
                 {{L"items", L"目录|数量"}, {L"widths", L"230|140"}, {L"rows", L"素材|5;>图片|2;>文档|3"}}},
                L"Models", L"树表", L"select,context,header,sort,filter,edit,paste,invalid,fold,hidden,lock",
                false, true),
            Define<WSDockManager>(
                L"WSDockManager",
                {L"停靠管理",
                 442,
                 246,
                 L"items,edges,panelsize,index",
                 {{L"items", L"资源|工作区"}, {L"edges", L"left|center"}, {L"panelsize", L"144"}}},
                L"Nodes", L"停靠", L"close,layout", true, true),
            Define<WSNodeEditor>(L"WSNodeEditor",
                                 {L"节点编辑",
                                  421,
                                  204,
                                  L"nodes,links",
                                  {{L"nodes", L"A|输入|16|28;B|输出|232|92"}, {L"links", L"A|B"}}},
                                 L"Nodes", L"节点编辑", L"connect,move,remove,select,zoom", false, true),
            Define<WSCanvasEditor>(L"WSCanvasEditor",
                                   {L"布局容器",
                                    355,
                                    190,
                                    L"layout,gap,inset,columns,tracks,index,labelwidth,flowheight,basis,grid",
                                    {{L"layout", L"free"}, {L"grid", L"12"}}},
                                   L"Nodes", L"画布", L"", true, false),
            Define<WSCodeEditor>(
                L"WSCodeEditor",
                {L"代码编辑", 366, 180, L"text,readonly,maxlength", {{L"text", L"int count = 1;"}}},
                L"Documents", L"代码编辑", L"change", false, true),
            Define<WSDiffViewer>(L"WSDiffViewer",
                                 {L"文本对比",
                                  420,
                                  186,
                                  L"before,after,lefttitle,righttitle",
                                  {{L"before", L"旧内容"}, {L"after", L"新内容"}}},
                                 L"Documents", L"文本比较", L"select", false, true),
            Define<WSReportViewer>(L"WSReportViewer",
                                   {L"报告预览", 350, 210, L"text", {{L"text", L"报告正文"}}}, L"Documents",
                                   L"分页报告", L"page", false, true),
            Define<WSFileExplorer>(
                L"WSFileExplorer",
                {L"文件浏览器", 390, 248, L"path,extensions,showhidden,mode", {{L"path", L"."}}}, L"Documents",
                L"文件浏览器", L"select,pick,navigate,invalid,cancel,clear", false, true),
            Define<WSRuler>(L"WSRuler",
                            {L"标尺",
                             360,
                             48,
                             L"min,max,value,divisions,precision",
                             {{L"value", L"40"}, {L"divisions", L"5"}}},
                            L"Schedule", L"标尺", L"change", false, true),
            Define<WSMinimap>(L"WSMinimap",
                              {L"缩略图",
                               250,
                               140,
                               L"viewwidth,viewheight,viewx,viewy",
                               {{L"viewwidth", L"0.5"}, {L"viewheight", L"0.5"}}},
                              L"Schedule", L"缩略图 视野", L"view", false, true),
            Define<WSGanttChart>(L"WSGanttChart",
                                 {L"甘特图",
                                  436,
                                  189,
                                  L"tasks,min,max,editable,step,labelwidth,title",
                                  {{L"tasks", L"设计|1|10|0.8;开发|8|22|0.3"}, {L"max", L"30"}}},
                                 L"Schedule", L"甘特图 任务", L"select,preview,commit", false, true),
            Define<WSChart>(L"WSChart",
                            {L"图表",
                             428,
                             235,
                             L"type,linewidth,colors,data,names,types,axes,legend,draggable,zoom,threshold,"
                             L"bandstart,bandend,cell",
                             {{L"type", L"line"}, {L"names", L"数据序列"}, {L"data", L"2,5,3,7,4,9,8"}}},
                            L"Charts", L"图表 折线 柱状 饼图 散点 热力", L"legend,point", false, true),
        };
        return entries;
    }
};

class WSRegistry::Storage final
{
  public:
    std::mutex lock;
    std::map<std::wstring, Registration> entries;
    std::map<std::wstring, std::wstring> sources;
    std::vector<std::unique_ptr<std::vector<std::wstring>>> versions;
    Storage()
    {
        auto tags = std::make_unique<std::vector<std::wstring>>();
        for (const auto& entry : Builtins::Entries())
        {
            entries.emplace(entry.info.tag, entry);
            tags->push_back(entry.info.tag);
        }
        versions.push_back(std::move(tags));
    }
};

WSRegistry::Storage& WSRegistry::Current()
{
    static Storage registry;
    return registry;
}

bool WSRegistry::ValidName(const std::wstring& tag)
{
    if (tag.size() < 3 || tag.size() > 128 || tag.rfind(L"WS", 0) != 0)
    {
        return false;
    }
    for (auto ch : tag)
    {
        if (!((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') || (ch >= L'0' && ch <= L'9') ||
              ch == L'_'))
        {
            return false;
        }
    }
    return true;
}

const WSRegistry::Registration* WSRegistry::Lookup(const std::wstring& tag)
{
    auto& registry = Current();
    std::lock_guard<std::mutex> guard(registry.lock);
    auto it = registry.entries.find(tag);
    return it == registry.entries.end() ? nullptr : &it->second;
}

bool WSRegistry::Reserved(const std::wstring& tag)
{
    static const std::set<std::wstring> native = {L"WSGrid",    L"WSViewport", L"WSVisual",
                                                  L"WSToolbar", L"WSCheck",    L"WSRadio",
                                                  L"WSSelect",  L"WSEdit",     L"WSDate"};
    return native.count(tag) || Lookup(tag);
}

std::wstring WSRegistry::Source(const std::wstring& tag)
{
    auto& registry = Current();
    std::lock_guard<std::mutex> guard(registry.lock);
    auto it = registry.sources.find(tag);
    return it == registry.sources.end() ? std::wstring{} : it->second;
}

// 先准备完整描述，全部检查通过后一次性发布。初始化回调不会在注册表锁内执行。
bool WSRegistry::RegisterBatch(std::vector<Registration> controls, const std::wstring& source,
                               std::wstring* error)
{
    auto fail = [&](const std::wstring& reason)
    {
        if (error)
        {
            *error = reason;
        }
        return false;
    };
    if (error)
    {
        error->clear();
    }
    if (controls.empty())
    {
        return fail(L"缺少控件定义");
    }
    std::map<std::wstring, Registration> pending;
    std::map<std::wstring, std::wstring> origins;
    for (auto& control : controls)
    {
        auto& info = control.info;
        const auto tag = info.tag;
        if (!ValidName(tag) || Reserved(tag) || pending.count(tag) || !control.create)
        {
            return fail(L"无效或重复的控件标签 " + tag);
        }
        if (info.label.empty())
        {
            info.label = tag;
        }
        if (info.category.empty())
        {
            info.category = L"Extensions";
        }
        if (info.width <= 0 || info.height <= 0)
        {
            return fail(L"无效的首选尺寸");
        }
        auto properties = std::move(info.properties);
        auto events = std::move(info.events);
        info.properties.clear();
        std::set<std::wstring> fields;
        for (const auto& field : properties)
        {
            if (field.name.empty() || field.name.find(L',') != std::wstring::npos ||
                !fields.insert(field.name).second)
            {
                return fail(L"属性名称无效或重复 " + field.name);
            }
            if ((L"," + info.fields + L",").find(L"," + field.name + L",") == std::wstring::npos)
            {
                if (!info.fields.empty())
                {
                    info.fields += L",";
                }
                info.fields += field.name;
            }
        }
        WSMetadata::Describe(info, L"");
        info.events = std::move(events);
        for (auto& field : properties)
        {
            auto it = std::find_if(info.properties.begin(), info.properties.end(),
                                   [&](const auto& item)
                                   {
                                       return item.name == field.name;
                                   });
            if (it == info.properties.end())
            {
                return fail(L"无法登记属性 " + field.name);
            }
            if (field.label.empty())
            {
                field.label = it->label;
            }
            if (field.description.empty())
            {
                field.description = field.label;
            }
            *it = std::move(field);
        }
        origins.emplace(tag, source.empty() ? L"application" : source);
        pending.emplace(tag, std::move(control));
    }
    auto& registry = Current();
    std::lock_guard<std::mutex> guard(registry.lock);
    auto next = std::make_unique<std::vector<std::wstring>>(*registry.versions.back());
    for (auto& pair : pending)
    {
        if (registry.entries.count(pair.first))
        {
            return fail(L"标签已存在 " + pair.first);
        }
        next->push_back(pair.first);
    }
    registry.versions.push_back(std::move(next));
    registry.entries.merge(pending);
    registry.sources.merge(origins);
    return true;
}

const WSControlInfo* WSMetadata::Find(const std::wstring& tag)
{
    auto entry = WSRegistry::Lookup(tag);
    return entry ? &entry->info : nullptr;
}

const std::vector<std::wstring>& WSWidget::Tags()
{
    auto& registry = WSRegistry::Current();
    std::lock_guard<std::mutex> guard(registry.lock);
    return *registry.versions.back();
}

std::shared_ptr<WSWidget> WSWidget::Create(const std::wstring& type)
{
    auto entry = WSRegistry::Lookup(type);
    if (!entry)
    {
        return {};
    }
    auto instance = entry->create();
    return instance;
}

class WSEditorFactories final
{
  public:
    std::mutex lock;
    std::map<std::wstring, WSPropertyEditorFactory::Factory> factories;
    static WSEditorFactories& Current()
    {
        static WSEditorFactories state;
        return state;
    }
};

bool WSPropertyEditorFactory::Register(const std::wstring& name, Factory factory)
{
    if (!factory || name.empty())
    {
        return false;
    }
    auto& state = WSEditorFactories::Current();
    std::lock_guard<std::mutex> guard(state.lock);
    return state.factories.emplace(name, std::move(factory)).second;
}

bool WSPropertyEditorFactory::Create(const std::wstring& name, WSItemDelegate& editor)
{
    Factory factory;
    auto& state = WSEditorFactories::Current();
    {
        std::lock_guard<std::mutex> guard(state.lock);
        auto it = state.factories.find(name);
        if (it == state.factories.end())
        {
            return false;
        }
        factory = it->second;
    }
    editor = factory();
    return true;
}

WSRegistry::Editor WSPropertyEditorFactory::Find(const std::wstring& tag, const std::wstring& key)
{
    const auto* entry = WSRegistry::Lookup(tag);
    if (!entry)
    {
        return {};
    }
    auto found = entry->editors.find(key);
    return found == entry->editors.end() ? WSRegistry::Editor{} : found->second;
}
