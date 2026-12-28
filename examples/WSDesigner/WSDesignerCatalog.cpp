#include "WSDesigner.h"

// 面板只列出本控件实际使用的属性，拖入时只写入创建示例所需的初值。
const std::map<std::wstring, WSDesigner::Spec>& WSDesigner::Catalog()
{
    static const std::map<std::wstring, Spec> catalog = {
        {L"WSIcon",
         {L"图标", 56, 56, L"icon,size,color,weight,filled", {{L"icon", L"star"}, {L"size", L"30"}}}},
        {L"WSButton",
         {L"按钮",
          138,
          38,
          L"text,icon,appearance,command,radius",
          {{L"text", L"按钮"}, {L"appearance", L"primary"}}}},
        {L"WSIconButton", {L"图标按钮", 44, 40, L"icon,text,appearance,command,radius", {{L"icon", L"plus"}}}},
        {L"WSToggleButton",
         {L"切换按钮",
          140,
          38,
          L"text,checked,icon,appearance,radius",
          {{L"text", L"切换"}, {L"checked", L"true"}}}},
        {L"WSSplitButton",
         {L"分裂按钮",
          170,
          40,
          L"text,items,icon,popupwidth,command,appearance",
          {{L"text", L"新建"}, {L"items", L"文档|表格|图表"}}}},
        {L"WSButtonGroup", {L"按钮组", 270, 40, L"items,index,radius", {{L"items", L"左对齐|居中|右对齐"}}}},
        {L"WSMenuBar",
         {L"菜单栏",
          320,
          38,
          L"items,groups,index,popupwidth",
          {{L"items", L"文件|编辑|视图"}, {L"groups", L"新建|打开|另存为;复制|粘贴;放大|缩小"}}}},
        {L"WSHyperlink", {L"超链接", 140, 38, L"text,command,icon", {{L"text", L"访问链接"}}}},
        {L"WSRating", {L"评分", 176, 34, L"value,max", {{L"value", L"3"}, {L"max", L"5"}}}},
        {L"WSSwitch", {L"开关", 168, 38, L"text,checked", {{L"text", L"自动更新"}, {L"checked", L"true"}}}},
        {L"WSSlider",
         {L"滑块", 282, 42, L"value,min,max,step,precision,unit,ticks,showvalue", {{L"value", L"40"}}}},
        {L"WSRangeSlider",
         {L"范围滑块",
          350,
          44,
          L"lower,upper,min,max,step,mingap,unit,precision,ticks,showvalue",
          {{L"lower", L"20"}, {L"upper", L"75"}}}},
        {L"WSAdjustSlider",
         {L"微调滑块",
          310,
          42,
          L"min,max,step,precision,showvalue",
          {{L"min", L"-1"}, {L"max", L"1"}, {L"step", L"0.01"}}}},
        {L"WSSpinBox",
         {L"数字输入",
          150,
          38,
          L"value,buttonlayout,min,max,step,precision,unit",
          {{L"value", L"10"}, {L"buttonlayout", L"sides"}}}},
        {L"WSTimeline",
         {L"时间轴",
          405,
          44,
          L"value,min,max,step,interval,showvalue,items",
          {{L"value", L"12"}, {L"interval", L"100"}}}},
        {L"WSGridEx",
         {L"表格",
          400,
          200,
          L"items,widths,rows,headers,editable,frozen,frozenrows,cellselection,showheader,rowlines,frame,"
          L"emptytext",
          {{L"items", L"名称|状态|数量"},
           {L"widths", L"150|120|110"},
           {L"rows", L"记录A|就绪|1;记录B|完成|2"},
           {L"editable", L"true"}}}},
        {L"WSTreeGrid",
         {L"树形表格",
          380,
          210,
          L"items,widths,rows,headers,editable,frozen,showheader,rowlines,frame,emptytext",
          {{L"items", L"目录|数量"}, {L"widths", L"230|140"}, {L"rows", L"素材|5;>图片|2;>文档|3"}}}},
        {L"WSPropertyGrid",
         {L"属性表",
          320,
          170,
          L"items,widths,rows,editable,showheader,rowlines,frame",
          {{L"items", L"属性|值"}, {L"rows", L"标题|窗口;宽度|320"}, {L"editable", L"true"}}}},
        {L"WSLayerTree",
         {L"图层树",
          308,
          180,
          L"items,widths,rows,showheader,frame",
          {{L"items", L"图层"}, {L"rows", L"默认图层;>底图;>标记"}}}},
        {L"WSLogView",
         {L"日志列表",
          362,
          174,
          L"items,widths,rows,showheader,rowlines,emptytext",
          {{L"items", L"级别|消息"}, {L"widths", L"90|260"}, {L"rows", L"INFO|启动完成;WARN|请检查配置"}}}},
        {L"WSNotificationCenter",
         {L"通知中心",
          305,
          150,
          L"items,rows,widths,showheader,emptytext",
          {{L"items", L"通知"}, {L"rows", L"更新成功;收到新消息"}}}},
        {L"WSChart",
         {L"图表",
          428,
          235,
          L"type,linewidth,colors,data,names,types,axes,legend,draggable,zoom,threshold,bandstart,bandend,cell",
          {{L"type", L"line"}, {L"names", L"数据序列"}, {L"data", L"2,5,3,7,4,9,8"}}}},
        {L"WSSparkline", {L"迷你趋势图", 222, 75, L"data,failed", {{L"data", L"5,2,4,7,5,9"}}}},
        {L"WSGauge", {L"仪表盘", 202, 150, L"value,min,max,unit,failed", {{L"value", L"58"}, {L"unit", L"%"}}}},
        {L"WSProgressRing", {L"进度环", 128, 128, L"value,min,max,failed", {{L"value", L"64"}}}},
        {L"WSStatistic",
         {L"统计数字",
          200,
          78,
          L"text,value,precision,unit,failed",
          {{L"text", L"总计"}, {L"value", L"128"}, {L"unit", L"项"}}}},
        {L"WSTaskProgress",
         {L"任务进度", 280, 55, L"text,value,min,max,failed", {{L"text", L"加载进度"}, {L"value", L"45"}}}},
        {L"WSToast",
         {L"消息提示", 256, 40, L"text,duration,failed", {{L"text", L"保存成功"}, {L"duration", L"3200"}}}},
        {L"WSSpinner", {L"等待动画", 56, 56, L"failed", {}}},
        {L"WSEmptyState", {L"空状态", 240, 114, L"text", {{L"text", L"暂无记录"}}}},
        {L"WSSkeleton", {L"骨架屏", 260, 118, L"active", {{L"active", L"true"}}}},
        {L"WSLoading", {L"加载遮罩", 240, 104, L"text,active", {{L"text", L"正在加载"}}}},
        {L"WSInfoBar", {L"信息栏", 280, 42, L"text,expanded", {{L"text", L"操作完成"}}}},
        {L"WSToolTip", {L"提示文字", 260, 40, L"text,expanded", {{L"text", L"使用提示"}}}},
        {L"WSBadge", {L"徽标", 74, 36, L"text", {{L"text", L"12"}}}},
        {L"WSAvatar", {L"头像", 60, 60, L"text", {{L"text", L"WS"}}}},
        {L"WSDivider", {L"分隔线", 280, 30, L"text,direction", {{L"text", L"分组"}}}},
        {L"WSCard", {L"卡片", 330, 186, L"text", {{L"text", L"卡片标题"}}}},
        {L"WSExpander",
         {L"折叠面板", 312, 162, L"text,expanded", {{L"text", L"展开内容"}, {L"expanded", L"true"}}}},
        {L"WSDrawer",
         {L"抽屉",
          368,
          210,
          L"text,expanded,panelwidth,side",
          {{L"text", L"侧栏"}, {L"expanded", L"true"}, {L"panelwidth", L"220"}}}},
        {L"WSForm", {L"表单容器", 330, 208, L"text", {{L"text", L"表单"}}}},
        {L"WSFormItem",
         {L"表单项", 315, 64, L"text,labelwidth,required,error", {{L"text", L"姓名"}, {L"labelwidth", L"88"}}}},
        {L"WSPopup",
         {L"弹出菜单",
          152,
          40,
          L"text,title,items,popupwidth,icon",
          {{L"text", L"操作"}, {L"items", L"修改|复制|删除"}}}},
        {L"WSDialog",
         {L"对话框",
          152,
          40,
          L"text,title,items,popupwidth,icon",
          {{L"text", L"打开对话框"}, {L"title", L"选择一个操作"}, {L"items", L"确定|取消"}}}},
        {L"WSMessageBox",
         {L"消息框",
          152,
          40,
          L"text,title,items,popupwidth",
          {{L"text", L"确认操作"}, {L"title", L"确认继续吗？"}, {L"items", L"确定|取消"}}}},
        {L"WSPopover",
         {L"气泡面板",
          150,
          40,
          L"text,title,items,popupwidth",
          {{L"text", L"查看更多"}, {L"title", L"更多操作"}, {L"items", L"详情|关闭"}}}},
        {L"WSTeachingTip",
         {L"引导提示",
          150,
          40,
          L"text,title,items,popupwidth",
          {{L"text", L"使用说明"}, {L"title", L"拖入控件开始设计"}, {L"items", L"知道了"}}}},
        {L"WSSearchBox",
         {L"搜索框", 242, 38, L"placeholder,text,maxlength,required", {{L"placeholder", L"搜索关键词"}}}},
        {L"WSClearEdit",
         {L"文本框", 242, 38, L"text,placeholder,maxlength,required", {{L"placeholder", L"请输入文字"}}}},
        {L"WSMultiSelect",
         {L"多选列表",
          236,
          168,
          L"items,checked,placeholder,maxlength",
          {{L"items", L"选项A|选项B|选项C"}, {L"checked", L"选项A"}}}},
        {L"WSTagEdit",
         {L"标签输入",
          242,
          168,
          L"items,text,placeholder,maxlength",
          {{L"items", L"标签A|标签B"}, {L"placeholder", L"输入标签"}}}},
        {L"WSExpressionEdit",
         {L"表达式",
          264,
          168,
          L"text,items,placeholder,maxlength",
          {{L"text", L"(A+B)"}, {L"items", L"A|B|C"}}}},
        {L"WSCommandPalette",
         {L"命令面板",
          262,
          196,
          L"items,placeholder,maxlength",
          {{L"items", L"新建|打开|保存|关闭"}, {L"placeholder", L"查找命令"}}}},
        {L"WSDateRangePicker",
         {L"日期区间", 306, 310, L"text,placeholder,required", {{L"text", L"2026-01-01 2026-01-07"}}}},
        {L"WSTimePicker", {L"时间选择", 202, 115, L"text,placeholder,required", {{L"text", L"09:30:00"}}}},
        {L"WSCalendar", {L"日历", 294, 310, L"text,placeholder,required", {{L"text", L"2026-01-01"}}}},
        {L"WSAutoComplete",
         {L"自动补全",
          245,
          38,
          L"items,text,placeholder,required,maxlength",
          {{L"items", L"上海|南京|广州"}, {L"placeholder", L"输入城市"}}}},
        {L"WSTreeSelect",
         {L"树形选择",
          245,
          38,
          L"items,text,placeholder,required",
          {{L"items", L"素材|素材/图片|素材/文档"}, {L"placeholder", L"选择目录"}}}},
        {L"WSCascader",
         {L"级联选择",
          245,
          38,
          L"items,text,placeholder,required",
          {{L"items", L"浙江/杭州|江苏/南京"}, {L"placeholder", L"选择地区"}}}},
        {L"WSMaskedEdit",
         {L"掩码输入",
          220,
          38,
          L"mask,text,placeholder,required",
          {{L"mask", L"###-####"}, {L"placeholder", L"000-0000"}}}},
        {L"WSIPAddressEdit", {L"地址输入", 225, 38, L"text,required,placeholder", {{L"text", L"127.0.0.1"}}}},
        {L"WSHotkeyEdit",
         {L"快捷键输入", 220, 38, L"text,placeholder,required", {{L"placeholder", L"按下快捷键"}}}},
        {L"WSUnitEdit",
         {L"单位输入",
          200,
          38,
          L"text,unit,min,max,required,placeholder",
          {{L"text", L"20"}, {L"unit", L"mm"}}}},
        {L"WSFilePicker",
         {L"文件选择",
          328,
          42,
          L"button,title,placeholder,path,extensions,mode,showhidden,value",
          {{L"button", L"浏览"}}}},
        {L"WSDirectoryPicker",
         {L"文件夹选择",
          330,
          42,
          L"button,title,placeholder,path,showhidden,value",
          {{L"button", L"选择目录"}}}},
        {L"WSFileExplorer", {L"文件浏览器", 390, 248, L"path,extensions,showhidden,mode", {{L"path", L"."}}}},
        {L"WSFileDrop", {L"文件拖放", 284, 106, L"text,extensions", {{L"text", L"拖入文件"}}}},
        {L"WSImageViewer", {L"图片查看器", 334, 204, L"text", {{L"text", L"图片预览"}}}},
        {L"WSImageGallery",
         {L"多图查看", 380, 220, L"text,columns,linked", {{L"columns", L"2"}, {L"linked", L"true"}}}},
        {L"WSRenderView", {L"自绘视口", 330, 210, L"text,pointerbuttons", {{L"text", L"自绘视口"}}}},
        {L"WSColorPicker", {L"颜色选择", 295, 198, L"value,colors,position", {{L"value", L"#465FD2"}}}},
        {L"WSColorRamp",
         {L"色带",
          272,
          55,
          L"colors,position",
          {{L"colors", L"#465FD2|#14B8A6|#F2BA52"}, {L"position", L"0.5"}}}},
        {L"WSMdiArea",
         {L"多文档区",
          415,
          232,
          L"items,layout,index,showtabs,closable,ratios,direction,doublelayout",
          {{L"items", L"文档一|文档二"}, {L"layout", L"tabs"}}}},
        {L"WSDockWidget", {L"停靠面板", 325, 194, L"text,collapsed,floating", {{L"text", L"工具面板"}}}},
        {L"WSSplitter", {L"分隔容器", 344, 185, L"direction,ratios,layout", {{L"ratios", L"0.5"}}}},
        {L"WSToolBox", {L"工具箱", 260, 200, L"items,index,collapsed,collapsible", {{L"items", L"常规|高级"}}}},
        {L"WSTabBar",
         {L"页签栏", 320, 38, L"items,index,columns,closable,showtabs", {{L"items", L"页面一|页面二|页面三"}}}},
        {L"WSRibbonBar",
         {L"功能区",
          410,
          105,
          L"categories,groups,page,icons,sections,sectionwidths,pagecaption",
          {{L"categories", L"开始|视图"}, {L"groups", L"新建|打开|保存;放大|缩小"}}}},
        {L"WSStatusBar", {L"状态栏", 342, 38, L"items,icons,index", {{L"items", L"就绪|正常|100%"}}}},
        {L"WSSegmented",
         {L"分段选择", 250, 38, L"items,index,appearance,direction", {{L"items", L"选项一|选项二"}}}},
        {L"WSBreadcrumb", {L"面包屑", 296, 38, L"items,index,icons", {{L"items", L"首页|目录|详情"}}}},
        {L"WSSideNav", {L"侧边导航", 214, 168, L"items,icons,index", {{L"items", L"首页|文档|设置"}}}},
        {L"WSSteps",
         {L"步骤",
          333,
          40,
          L"items,index,direction,colors",
          {{L"items", L"填写|确认|完成"}, {L"index", L"1"}}}},
        {L"WSFloatingToolbar",
         {L"浮动工具栏", 260, 38, L"items,icons,direction,index", {{L"items", L"选择|移动|旋转"}}}},
        {L"WSContextMenu", {L"右键菜单", 180, 138, L"items,icons,index", {{L"items", L"复制|粘贴|删除"}}}},
        {L"WSLegend",
         {L"图例",
          296,
          40,
          L"items,colors,direction",
          {{L"items", L"系列A|系列B"}, {L"colors", L"#465FD2|#14B8A6"}}}},
        {L"WSDockManager",
         {L"停靠管理",
          442,
          246,
          L"items,edges,panelsize,index",
          {{L"items", L"资源|工作区"}, {L"edges", L"left|center"}, {L"panelsize", L"144"}}}},
        {L"WSNodeEditor",
         {L"节点编辑",
          421,
          204,
          L"nodes,links",
          {{L"nodes", L"A|输入|16|28;B|输出|232|92"}, {L"links", L"A|B"}}}},
        {L"WSCanvasEditor",
         {L"布局容器",
          355,
          190,
          L"layout,gap,inset,columns,tracks,grid",
          {{L"layout", L"free"}, {L"grid", L"12"}}}},
        {L"WSCodeEditor", {L"代码编辑", 366, 180, L"text,readonly,maxlength", {{L"text", L"int count = 1;"}}}},
        {L"WSDiffViewer",
         {L"文本对比",
          420,
          186,
          L"before,after,lefttitle,righttitle",
          {{L"before", L"旧内容"}, {L"after", L"新内容"}}}},
        {L"WSReportViewer", {L"报告预览", 350, 210, L"text", {{L"text", L"报告正文"}}}},
        {L"WSRuler",
         {L"标尺", 360, 48, L"min,max,value,divisions,precision", {{L"value", L"40"}, {L"divisions", L"5"}}}},
        {L"WSMinimap",
         {L"缩略图",
          250,
          140,
          L"viewwidth,viewheight,viewx,viewy",
          {{L"viewwidth", L"0.5"}, {L"viewheight", L"0.5"}}}},
        {L"WSGanttChart",
         {L"甘特图",
          436,
          189,
          L"tasks,min,max,editable,step,labelwidth,title",
          {{L"tasks", L"设计|1|10|0.8;开发|8|22|0.3"}, {L"max", L"30"}}}},
    };
    return catalog;
}

const WSDesigner::Spec& WSDesigner::Definition(const std::wstring& type)
{
    static const Spec horizontal{
        L"横向布局", 420, 94, L"", {{L"layout", L"horizontal"}, {L"gap", L"8"}, {L"inset", L"10"}}};
    static const Spec vertical{
        L"纵向布局", 280, 264, L"", {{L"layout", L"vertical"}, {L"gap", L"8"}, {L"inset", L"10"}}};
    static const Spec grid{L"网格布局",
                           420,
                           256,
                           L"",
                           {{L"layout", L"grid"}, {L"gap", L"8"}, {L"inset", L"10"}, {L"columns", L"2"}}};
    if (type == L"horizontal")
    {
        return horizontal;
    }
    if (type == L"vertical")
    {
        return vertical;
    }
    if (type == L"grid")
    {
        return grid;
    }
    static const Spec generic{L"基础控件", 160, 36, L"text"};
    static const Spec layout{L"布局容器", 370, 220, L"childmargin,padding"};
    const auto it = Catalog().find(type);
    if (it != Catalog().end())
    {
        return it->second;
    }
    return IsLayout(type) ? layout : generic;
}

std::wstring WSDesigner::Caption(const std::wstring& field)
{
    static const std::map<std::wstring, std::wstring> labels = {{L"track", L"布局尺寸"},
                                                                {L"gap", L"间距"},
                                                                {L"inset", L"内边距"},
                                                                {L"tracks", L"尺寸与权重"},
                                                                {L"windowwidth", L"窗口宽度"},
                                                                {L"windowheight", L"窗口高度"},
                                                                {L"buttonlayout", L"按钮布局"},
                                                                {L"linewidth", L"线宽"},
                                                                {L"columnname", L"当前列名"},
                                                                {L"columnwidth", L"当前列宽"},
                                                                {L"name", L"对象名"},
                                                                {L"x", L"横坐标"},
                                                                {L"y", L"纵坐标"},
                                                                {L"width", L"宽度"},
                                                                {L"height", L"高度"},
                                                                {L"items", L"选项"},
                                                                {L"widths", L"列宽"},
                                                                {L"rows", L"行数据"},
                                                                {L"headers", L"分组表头"},
                                                                {L"editable", L"允许编辑"},
                                                                {L"frozen", L"冻结列数"},
                                                                {L"frozenrows", L"冻结行数"},
                                                                {L"cellselection", L"框选单元格"},
                                                                {L"rowlines", L"行分隔线"},
                                                                {L"frame", L"边框"},
                                                                {L"showheader", L"显示表头"},
                                                                {L"emptytext", L"空数据提示"},
                                                                {L"text", L"文本"},
                                                                {L"icon", L"图标"},
                                                                {L"icons", L"图标列表"},
                                                                {L"appearance", L"外观"},
                                                                {L"checked", L"选中状态"},
                                                                {L"command", L"命令"},
                                                                {L"radius", L"圆角"},
                                                                {L"title", L"标题"},
                                                                {L"popupwidth", L"弹层宽度"},
                                                                {L"groups", L"选项分组"},
                                                                {L"min", L"最小值"},
                                                                {L"max", L"最大值"},
                                                                {L"value", L"当前值"},
                                                                {L"lower", L"下限"},
                                                                {L"upper", L"上限"},
                                                                {L"step", L"步长"},
                                                                {L"precision", L"小数位数"},
                                                                {L"unit", L"单位"},
                                                                {L"ticks", L"刻度数"},
                                                                {L"showvalue", L"显示数值"},
                                                                {L"mingap", L"最小间距"},
                                                                {L"interval", L"间隔毫秒"},
                                                                {L"index", L"选中序号"},
                                                                {L"type", L"图形类型"},
                                                                {L"types", L"各序列图形"},
                                                                {L"names", L"系列名"},
                                                                {L"data", L"数据"},
                                                                {L"axes", L"坐标轴"},
                                                                {L"legend", L"显示图例"},
                                                                {L"draggable", L"允许拖动"},
                                                                {L"zoom", L"滚轮缩放"},
                                                                {L"threshold", L"阈值"},
                                                                {L"bandstart", L"色带起点"},
                                                                {L"bandend", L"色带终点"},
                                                                {L"cell", L"热力格尺寸"},
                                                                {L"failed", L"失败状态"},
                                                                {L"duration", L"持续毫秒"},
                                                                {L"active", L"启用动画"},
                                                                {L"expanded", L"默认展开"},
                                                                {L"direction", L"方向"},
                                                                {L"panelwidth", L"面板宽度"},
                                                                {L"side", L"展开方向"},
                                                                {L"labelwidth", L"标签宽度"},
                                                                {L"required", L"必填"},
                                                                {L"error", L"错误提示"},
                                                                {L"placeholder", L"占位文字"},
                                                                {L"maxlength", L"最大长度"},
                                                                {L"mask", L"输入格式"},
                                                                {L"button", L"按钮文字"},
                                                                {L"path", L"起始目录"},
                                                                {L"extensions", L"文件后缀"},
                                                                {L"mode", L"选择模式"},
                                                                {L"showhidden", L"隐藏文件"},
                                                                {L"columns", L"每行列数"},
                                                                {L"linked", L"联动"},
                                                                {L"pointerbuttons", L"鼠标按键"},
                                                                {L"colors", L"色值列表"},
                                                                {L"position", L"色标位置"},
                                                                {L"layout", L"布局方式"},
                                                                {L"showtabs", L"显示标签"},
                                                                {L"closable", L"允许关闭"},
                                                                {L"ratios", L"分割比例"},
                                                                {L"doublelayout", L"双击切换"},
                                                                {L"collapsed", L"收起"},
                                                                {L"floating", L"浮动"},
                                                                {L"collapsible", L"可折叠"},
                                                                {L"categories", L"功能页名称"},
                                                                {L"page", L"默认页"},
                                                                {L"sections", L"分区列表"},
                                                                {L"sectionwidths", L"分区宽度"},
                                                                {L"pagecaption", L"页标题"},
                                                                {L"edges", L"停靠位置"},
                                                                {L"panelsize", L"面板尺寸"},
                                                                {L"nodes", L"节点"},
                                                                {L"links", L"连线"},
                                                                {L"grid", L"网格间距"},
                                                                {L"readonly", L"只读"},
                                                                {L"before", L"原文"},
                                                                {L"after", L"修改后"},
                                                                {L"lefttitle", L"左栏标题"},
                                                                {L"righttitle", L"右栏标题"},
                                                                {L"divisions", L"等分数"},
                                                                {L"viewwidth", L"视野宽度"},
                                                                {L"viewheight", L"视野高度"},
                                                                {L"viewx", L"视野横坐标"},
                                                                {L"viewy", L"视野纵坐标"},
                                                                {L"tasks", L"任务列表"},
                                                                {L"size", L"图标大小"},
                                                                {L"color", L"图标颜色"},
                                                                {L"weight", L"线宽"},
                                                                {L"filled", L"填充"},
                                                                {L"enabled", L"可用"},
                                                                {L"visible", L"可见"},
                                                                {L"theme", L"主题"},
                                                                {L"density", L"密度"},
                                                                {L"accent", L"强调色"},
                                                                {L"childmargin", L"子项间距"},
                                                                {L"padding", L"内边距"},
                                                                {L"margin", L"外边距"}};
    const auto it = labels.find(field);
    return it == labels.end() ? field : it->second;
}

WSItemDelegate WSDesigner::Delegate(const std::wstring& key, const std::wstring& tag)
{
    using Kind = WSItemDelegate::Kind;
    static const std::set<std::wstring> numbers = {
        L"x",          L"y",         L"width",      L"height",     L"min",       L"max",
        L"lower",      L"upper",     L"step",       L"mingap",     L"precision", L"index",
        L"ticks",      L"interval",  L"duration",   L"columns",    L"position",  L"size",
        L"weight",     L"radius",    L"labelwidth", L"panelwidth", L"frozen",    L"frozenrows",
        L"popupwidth", L"maxlength", L"panelsize",  L"divisions",  L"viewwidth", L"viewheight",
        L"viewx",      L"viewy",     L"grid",       L"cell",       L"page",      L"childmargin"};
    static const std::set<std::wstring> flags = {
        L"enabled",    L"visible",  L"showvalue",     L"editable", L"rowlines",
        L"showheader", L"frame",    L"cellselection", L"legend",   L"zoom",
        L"draggable",  L"failed",   L"active",        L"expanded", L"required",
        L"showhidden", L"linked",   L"showtabs",      L"closable", L"doublelayout",
        L"collapsed",  L"floating", L"collapsible",   L"readonly", L"filled"};
    static const std::map<std::wstring, std::wstring> choices = {
        {L"theme", L"light|dark|office|ide|minimal|business"},
        {L"density", L"normal|compact|comfortable"},
        {L"type", L"line|curve|area|bar|scatter|pie|heatmap|donut|radar|horizontal|error|stacked|box|polar"},
        {L"direction", L"horizontal|vertical"},
        {L"side", L"left|right"},
        {L"pointerbuttons", L"default|all"},
        {L"layout", L"tabs|split|tile|cascade"}};
    if (tag == L"WSCanvasEditor" && key == L"layout")
    {
        WSItemDelegate editor{Kind::Choice, {L"free", L"horizontal", L"vertical", L"grid"}};
        editor.choiceLabels = {L"自由定位", L"横向布局", L"纵向布局", L"网格布局"};
        return editor;
    }
    if (tag == L"WSSpinBox" && key == L"buttonlayout")
    {
        WSItemDelegate editor{Kind::Choice, {L"sides", L"right"}};
        editor.choiceLabels = {L"左右减加按钮", L"右侧上下箭头"};
        return editor;
    }
    if (flags.count(key) || (key == L"checked" && tag != L"WSMultiSelect"))
    {
        return {Kind::Check};
    }
    if (key == L"colors")
    {
        return {Kind::ColorList};
    }
    if (key == L"gap" || key == L"inset" || key == L"windowwidth" || key == L"windowheight" ||
        key == L"columnwidth" || key == L"linewidth" || key == L"threshold" || key == L"bandstart" ||
        key == L"bandend" || numbers.count(key) ||
        (key == L"value" && tag != L"WSFilePicker" && tag != L"WSDirectoryPicker" && tag != L"WSColorPicker"))
    {
        // 步进是属性编辑器的行为，和画布上目标控件的按钮布局相互独立。
        WSItemDelegate editor{Kind::Number};
        editor.step = 1;
        static const std::set<std::wstring> decimal = {
            L"value",     L"lower",      L"upper", L"min",   L"max",       L"step",      L"mingap", L"position",
            L"viewwidth", L"viewheight", L"viewx", L"viewy", L"threshold", L"bandstart", L"bandend"};
        editor.integral = !decimal.count(key);
        if (editor.integral)
        {
            editor.minimum = 0;
            editor.maximum = 100000000;
        }
        if (key == L"gap" || key == L"inset")
        {
            editor.maximum = 4096;
            editor.initial = key == L"gap" ? 8 : 0;
        }
        else if (key == L"windowwidth" || key == L"windowheight")
        {
            editor.minimum = 1;
            editor.maximum = 32767;
        }
        else if (key == L"width" || key == L"height" || key == L"x" || key == L"y")
        {
            editor.minimum = key == L"width" || key == L"height" ? 1 : 0;
            editor.maximum = 32767;
        }
        else if (key == L"columnwidth")
        {
            editor.minimum = 36;
            editor.maximum = 2000;
            editor.initial = 120;
        }
        else if (key == L"linewidth" || key == L"weight")
        {
            editor.minimum = key == L"linewidth" ? 1 : 0;
            editor.maximum = 64;
            editor.initial = key == L"linewidth" ? 2 : 0;
        }
        else if (key == L"precision")
        {
            editor.maximum = 10;
        }
        else if (key == L"max")
        {
            editor.initial = tag == L"WSRating" ? 5 : 100;
        }
        else if (key == L"size" || key == L"columns" || key == L"divisions")
        {
            editor.minimum = 1;
            editor.initial = key == L"size" ? 24 : key == L"divisions" ? 10 : 1;
        }
        else if (key == L"position" || key == L"viewwidth" || key == L"viewheight" || key == L"viewx" ||
                 key == L"viewy")
        {
            editor.minimum = key == L"viewwidth" || key == L"viewheight" ? .01 : 0;
            editor.maximum = 1;
            editor.step = .01;
            editor.initial = key == L"viewx" || key == L"viewy" ? 0 : .5;
        }
        else if (key == L"step")
        {
            editor.minimum = 1e-10;
            editor.initial = tag == L"WSAdjustSlider" ? .01 : 1;
            editor.step = tag == L"WSAdjustSlider" ? .01 : 1;
        }
        else if (key == L"radius")
        {
            editor.initial = WSThemeManager::Current().radius;
        }
        return editor;
    }
    if (key == L"accent" || key == L"color" || key == L"bkcolor" || key == L"textcolor" ||
        key == L"bordercolor" || (key == L"value" && tag == L"WSColorPicker"))
    {
        return {Kind::Color};
    }
    if (key == L"mode")
    {
        return {Kind::Choice, Split(tag == L"WSFilePicker" ? L"file|directory|save" : L"file|directory", L'|')};
    }
    if (key == L"appearance")
    {
        return {Kind::Choice, Split(tag == L"WSSegmented" ? L"normal|dock" : L"normal|primary|danger", L'|')};
    }
    auto it = choices.find(key);
    if (it != choices.end())
    {
        return {Kind::Choice, Split(it->second, L'|')};
    }
    return {};
}

bool WSDesigner::IsTable(const std::wstring& tag)
{
    return tag == L"WSGridEx" || tag == L"WSPropertyGrid" || tag == L"WSTreeGrid" || tag == L"WSLayerTree" ||
           tag == L"WSLogView" || tag == L"WSNotificationCenter";
}

bool WSDesigner::IsLayout(const std::wstring& tag)
{
    return tag == L"VBox" || tag == L"HBox" || tag == L"Box" || tag == L"TabBox";
}

bool WSDesigner::IsContainer(const std::wstring& tag)
{
    static const std::set<std::wstring> types = {
        L"WSCanvasEditor", L"WSCard",    L"WSSplitter",   L"WSForm",        L"WSFormItem",
        L"WSExpander",     L"WSDrawer",  L"WSDockWidget", L"WSDockManager", L"WSMdiArea",
        L"WSTabBar",       L"WSToolBox", L"WSRibbonBar"};
    return types.count(tag) || IsLayout(tag);
}
