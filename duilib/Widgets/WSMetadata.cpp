#include "WSMetadata.h"
#include "WSColor.h"
#include "WSCanvasEditor.h"
#include <sstream>
#include <limits>

std::wstring WSMetadata::Caption(const std::wstring& field)
{
    static const std::map<std::wstring, std::wstring> labels = {{L"accessibleName", L"名称"},
                                                                {L"accessibleDescription", L"说明"},
                                                                {L"accessibleRole", L"角色"},
                                                                {L"accessibleHidden", L"隐藏"},
                                                                {L"accessibleUnit", L"单位"},
                                                                {L"accessibleLabelledBy", L"关联标签"},
                                                                {L"track", L"布局尺寸"},
                                                                {L"minwidth", L"最小宽度"},
                                                                {L"minheight", L"最小高度"},
                                                                {L"maxwidth", L"最大宽度"},
                                                                {L"maxheight", L"最大高度"},
                                                                {L"alignx", L"水平对齐"},
                                                                {L"aligny", L"垂直对齐"},
                                                                {L"colspan", L"跨列数"},
                                                                {L"rowspan", L"跨行数"},
                                                                {L"anchors", L"锚点"},
                                                                {L"tabstop", L"参与焦点切换"},
                                                                {L"spacebefore", L"前置留白"},
                                                                {L"spaceafter", L"后置留白"},
                                                                {L"layoutwidth", L"首选宽度"},
                                                                {L"layoutheight", L"首选高度"},
                                                                {L"basis", L"参考尺寸"},
                                                                {L"margin", L"外边距"},
                                                                {L"positions", L"子项坐标"},
                                                                {L"flowheight", L"换行高度"},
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
                                                                {L"multiple", L"允许多选"},
                                                                {L"filename", L"初始文件名"},
                                                                {L"kind", L"消息类型"},
                                                                {L"browsermode", L"浏览器模式"},
                                                                {L"zoomfactor", L"页面缩放"},
                                                                {L"framerate", L"帧率"},
                                                                {L"url", L"网页地址"},
                                                                {L"presentation", L"弹出方式"},
                                                                {L"content", L"正文"},
                                                                {L"layoutfile", L"布局文件"},
                                                                {L"modal", L"模态窗口"},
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

WSItemDelegate WSMetadata::Rules(const std::wstring& key, const std::wstring& tag)
{
    using Kind = WSItemDelegate::Kind;
    static const std::set<std::wstring> numbers = {
        L"zoomfactor", L"framerate",  L"x",          L"y",          L"width",      L"height",     L"min",
        L"max",        L"lower",      L"upper",      L"step",       L"mingap",     L"precision",  L"index",
        L"ticks",      L"interval",   L"duration",   L"columns",    L"position",   L"size",       L"weight",
        L"radius",     L"labelwidth", L"panelwidth", L"frozen",     L"frozenrows", L"popupwidth", L"maxlength",
        L"panelsize",  L"divisions",  L"viewwidth",  L"viewheight", L"viewx",      L"viewy",      L"grid",
        L"cell",       L"page",       L"childmargin"};
    static const std::set<std::wstring> flags = {
        L"enabled",       L"visible",    L"showvalue", L"editable",    L"rowlines", L"showheader", L"frame",
        L"cellselection", L"legend",     L"zoom",      L"draggable",   L"failed",   L"active",     L"expanded",
        L"required",      L"showhidden", L"multiple",  L"modal",       L"linked",   L"showtabs",   L"closable",
        L"doublelayout",  L"collapsed",  L"floating",  L"collapsible", L"readonly", L"filled"};
    static const std::map<std::wstring, std::wstring> choices = {
        {L"kind", L"info|warning|error|question"},
        {L"browsermode", L"offscreen|native"},
        {L"presentation", L"window|inline"},
        {L"theme", L"light|dark|office|ide|minimal|business"},
        {L"density", L"normal|compact|comfortable"},
        {L"type", L"line|curve|area|bar|scatter|pie|heatmap|donut|radar|horizontal|error|stacked|box|polar"},
        {L"direction", L"horizontal|vertical"},
        {L"side", L"left|right"},
        {L"pointerbuttons", L"default|all"},
        {L"alignx", L"stretch|start|center|end"},
        {L"aligny", L"stretch|start|center|end"},
        {L"layout", L"tabs|split|tile|cascade"}};
    if (key == L"accessibleHidden")
    {
        return {Kind::Check};
    }
    if (key == L"accessibleRole")
    {
        return {
            Kind::Choice,
            Split(L"auto|group|button|switch|slider|spin|text|edit|table|tree|chart|progress|list|tab", L'|')};
    }
    if (tag == L"WSCanvasEditor" && key == L"layout")
    {
        WSItemDelegate editor{
            Kind::Choice,
            {L"free", L"horizontal", L"vertical", L"grid", L"flow", L"form", L"stack", L"anchor"}};
        editor.choiceLabels = {L"自由定位", L"横向布局", L"纵向布局", L"网格布局",
                               L"自动换行", L"表单布局", L"堆叠布局", L"锚点布局"};
        return editor;
    }
    if (tag == L"WSSpinBox" && key == L"buttonlayout")
    {
        WSItemDelegate editor{Kind::Choice, {L"sides", L"right"}};
        editor.choiceLabels = {L"左右减加按钮", L"右侧上下箭头"};
        return editor;
    }
    if (key == L"tabstop" || flags.count(key) || (key == L"checked" && tag != L"WSMultiSelect"))
    {
        return {Kind::Check};
    }
    if (key == L"colors")
    {
        return {Kind::ColorList};
    }
    if (key == L"minwidth" || key == L"minheight" || key == L"maxwidth" || key == L"maxheight" ||
        key == L"layoutwidth" || key == L"layoutheight" || key == L"colspan" || key == L"rowspan" ||
        key == L"flowheight" || key == L"spacebefore" || key == L"spaceafter")
    {
        WSItemDelegate edit{Kind::Number};
        edit.integral = true;
        edit.step = 1;
        bool span = key == L"rowspan" || key == L"colspan";
        edit.minimum = (span || key == L"flowheight") ? 1 : 0;
        edit.maximum = span ? 256 : 32767;
        edit.initial = span                                          ? 1
                       : key == L"flowheight"                        ? 36
                       : (key == L"maxwidth" || key == L"maxheight") ? 32767
                                                                     : 0;
        return edit;
    }
    if (key == L"zoomfactor" || key == L"framerate")
    {
        WSItemDelegate editor{Kind::Number};
        editor.integral = key == L"framerate";
        editor.minimum = editor.integral ? 1 : 0.25;
        editor.maximum = editor.integral ? 60 : 5;
        editor.initial = editor.integral ? 30 : 1;
        editor.step = editor.integral ? 1 : 0.1;
        return editor;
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
        else if (key == L"columns" && tag == L"WSCanvasEditor")
        {
            editor.minimum = 1;
            editor.maximum = 256;
            editor.initial = 2;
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

std::vector<std::wstring> WSMetadata::Split(const std::wstring& input, wchar_t delimiter)
{
    std::vector<std::wstring> result;
    std::wistringstream stream(input);
    for (std::wstring s; std::getline(stream, s, delimiter);)
    {
        result.push_back(s);
    }
    return result;
}

WSPropertyInfo::Update WSMetadata::Impact(const std::wstring& tag, const std::wstring& key)
{
    using Update = WSPropertyInfo::Update;
    if (key.rfind(L"accessible", 0) == 0)
    {
        return Update::Paint;
    }
    static const std::set<std::wstring> paint = {
        L"name",      L"tooltip",   L"placeholder", L"enabled",  L"icon",     L"appearance",
        L"radius",    L"tabstop",   L"acceptfiles", L"accent",   L"editable", L"rowlines",
        L"frame",     L"emptytext", L"color",       L"weight",   L"filled",   L"zoom",
        L"threshold", L"draggable", L"unit",        L"required", L"legend",   L"pointerbuttons"};
    static const std::set<std::wstring> measure = {L"width",    L"height",    L"minwidth",    L"minheight",
                                                   L"maxwidth", L"maxheight", L"layoutwidth", L"layoutheight",
                                                   L"density",  L"theme",     L"margin",      L"visible"};
    static const std::set<std::wstring> arrange = {L"alignx",  L"aligny",      L"colspan",   L"rowspan",
                                                   L"anchors", L"spacebefore", L"spaceafter"};
    if (key == L"widths" || key == L"headers" || key == L"frozen" || key == L"frozenrows" ||
        key == L"showheader" || key == L"cellselection")
    {
        return Update::Paint;
    }
    if (measure.count(key))
    {
        return Update::Measure;
    }
    if (arrange.count(key) || (tag == L"WSCanvasEditor" && !paint.count(key)))
    {
        return Update::Arrange;
    }
    if (paint.count(key) || key == L"buttonlayout" || key == L"linewidth")
    {
        return Update::Paint;
    }
    return Update::Reload;
}

std::wstring WSMetadata::Default(const std::wstring& tag, const std::wstring& key)
{
    static const std::map<std::wstring, std::wstring> defaults = {{L"buttonlayout", L"sides"},
                                                                  {L"presentation", L"window"},
                                                                  {L"kind", L"info"},
                                                                  {L"linewidth", L"2"},
                                                                  {L"weight", L"0"},
                                                                  {L"gap", L"8"},
                                                                  {L"inset", L"0"},
                                                                  {L"colspan", L"1"},
                                                                  {L"anchors", L"left|top"},
                                                                  {L"minwidth", L"0"},
                                                                  {L"minheight", L"0"},
                                                                  {L"maxwidth", L"32767"},
                                                                  {L"maxheight", L"32767"},
                                                                  {L"spacebefore", L"0"},
                                                                  {L"spaceafter", L"0"},
                                                                  {L"rowspan", L"1"},
                                                                  {L"alignx", L"stretch"},
                                                                  {L"aligny", L"stretch"},
                                                                  {L"index", L"0"},
                                                                  {L"flowheight", L"36"},
                                                                  {L"position", L"0.5"},
                                                                  {L"divisions", L"10"},
                                                                  {L"panelwidth", L"280"},
                                                                  {L"panelsize", L"210"},
                                                                  {L"duration", L"3200"},
                                                                  {L"interval", L"100"},
                                                                  {L"maxlength", L"4096"},
                                                                  {L"size", L"24"},
                                                                  {L"direction", L"horizontal"},
                                                                  {L"side", L"right"},
                                                                  {L"type", L"line"},
                                                                  {L"frozen", L"0"},
                                                                  {L"frozenrows", L"0"},
                                                                  {L"viewwidth", L"0.5"},
                                                                  {L"viewheight", L"0.5"},
                                                                  {L"viewx", L"0"},
                                                                  {L"viewy", L"0"}};
    if (key == L"accessibleRole")
    {
        return L"auto";
    }
    if (key == L"tabstop")
    {
        const auto* info = Find(tag);
        return !info || info->tabStop ? L"true" : L"false";
    }
    if (key == L"layout")
    {
        return tag == L"WSCanvasEditor" ? L"free" : tag == L"WSSplitter" ? L"split" : L"tabs";
    }
    if (key == L"labelwidth")
    {
        return L"110";
    }
    if (key == L"columns" && tag == L"WSCanvasEditor")
    {
        return L"2";
    }
    if (key == L"maxlength" && tag == L"WSCodeEditor")
    {
        return L"1048576";
    }
    if (key == L"step")
    {
        return tag == L"WSAdjustSlider" ? L"0.01" : L"1";
    }
    if (key == L"min" && tag != L"WSUnitEdit")
    {
        return tag == L"WSAdjustSlider" ? L"-1" : L"0";
    }
    if (key == L"max" && tag != L"WSUnitEdit")
    {
        return tag == L"WSAdjustSlider" ? L"1"
               : tag == L"WSRating"     ? L"5"
               : tag == L"WSGanttChart" ? L"30"
                                        : L"100";
    }
    auto found = defaults.find(key);
    if (found != defaults.end())
    {
        return found->second;
    }
    if (Rules(key, tag).type == WSItemDelegate::Kind::Check)
    {
        static const std::set<std::wstring> on = {L"modal",        L"enabled",    L"visible", L"showvalue",
                                                  L"legend",       L"zoom",       L"active",  L"expanded",
                                                  L"showtabs",     L"showheader", L"linked",  L"rowlines",
                                                  L"doublelayout", L"collapsible"};
        const bool valid = on.count(key) || (key == L"editable" && tag == L"WSPropertyGrid");
        return valid && !(tag == L"WSDrawer" && key == L"expanded") ? L"true" : L"false";
    }
    return {};
}

void WSMetadata::Describe(WSControlInfo& info, const std::wstring& events)
{
    static const std::map<std::wstring, std::wstring> hints = {
        {L"items", L"用 | 分隔各项"},
        {L"widths", L"用 | 分隔各列宽度"},
        {L"headers", L"相邻同名列合并为一组"},
        {L"rows", L"单元格用 | 分隔，行用分号分隔"},
        {L"buttonlayout", L"sides 为左右减加，right 为右侧上下箭头"},
        {L"tracks", L"48 表示固定尺寸，* 和 2* 按 1 比 2 分配剩余空间"},
        {L"weight", L"0 表示自动线宽"},
        {L"anchors", L"用 | 连接 left、top、right、bottom"},
        {L"basis", L"参考宽度和高度，用英文逗号分隔"},
        {L"positions", L"每个子项填 x,y,宽,高，多项用分号分隔"},
        {L"tabstop", L"是否参与 Tab 键焦点切换"}};
    info.events = Split(events, L',');
    auto keys = Split(info.fields, L',');
    for (auto key :
         {L"name",     L"enabled",   L"visible",  L"theme",     L"density",     L"accent",       L"tabstop",
          L"minwidth", L"minheight", L"maxwidth", L"maxheight", L"layoutwidth", L"layoutheight", L"alignx",
          L"aligny",   L"colspan",   L"rowspan",  L"anchors",   L"spacebefore", L"spaceafter"})
    {
        keys.emplace_back(key);
    }
    // 宿主尺寸与自由布局位置也属于公开属性。设计器在画布上单独编辑这些值。
    for (auto key : {L"accessibleName", L"accessibleDescription", L"accessibleRole", L"accessibleHidden",
                     L"accessibleUnit", L"accessibleLabelledBy"})
    {
        keys.emplace_back(key);
    }
    keys.emplace_back(L"margin");
    keys.emplace_back(L"width");
    keys.emplace_back(L"height");
    if (info.tag == L"WSCanvasEditor")
    {
        keys.emplace_back(L"positions");
    }
    std::set<std::wstring> added;
    for (const auto& key : keys)
    {
        if (key.empty() || !added.insert(key).second)
        {
            continue;
        }
        WSPropertyInfo property;
        property.name = key;
        property.label = info.tag == L"WSCanvasEditor" && key == L"columns" ? L"网格列数" : Caption(key);
        property.editor = Rules(key, info.tag);
        property.update = Impact(info.tag, key);
        property.defaultValue =
            key == L"tabstop" ? (info.tabStop ? L"true" : L"false") : Default(info.tag, key);
        auto hint = hints.find(key);
        property.description = hint == hints.end() ? property.label : hint->second;
        info.properties.push_back(std::move(property));
    }
}

const WSPropertyInfo* WSMetadata::Property(const std::wstring& tag, const std::wstring& key)
{
    auto info = Find(tag);
    if (info)
    {
        for (const auto& field : info->properties)
        {
            if (field.name == key)
            {
                return &field;
            }
        }
    }
    return nullptr;
}

WSItemDelegate WSMetadata::Editor(const std::wstring& key, const std::wstring& tag)
{
    auto field = Property(tag, key);
    return field ? field->editor : Rules(key, tag);
}

// 编辑器和强类型接口共用校验规则。空字符串可用于恢复可选属性的默认值。
bool WSMetadata::Validate(const std::wstring& tag, const std::wstring& key, const std::wstring& value,
                          std::wstring* reason)
{
    if (reason)
    {
        reason->clear();
    }
    auto fail = [reason](const wchar_t* message)
    {
        if (reason)
        {
            *reason = message;
        }
        return false;
    };
    if (key.empty())
    {
        return fail(L"属性名不能为空。");
    }
    if (value.empty())
    {
        return true;
    }
    if ((key == L"layoutwidth" || key == L"layoutheight") && value == L"auto")
    {
        return true;
    }
    if ((key == L"width" || key == L"height") && (value == L"stretch" || value == L"auto"))
    {
        return true;
    }
    auto editor = Editor(key, tag);
    if (editor.valid && !editor.valid(value))
    {
        return fail(L"属性值未通过控件校验。");
    }
    using Kind = WSItemDelegate::Kind;
    if (editor.type == Kind::Number)
    {
        std::wistringstream in(value);
        in.imbue(std::locale::classic());
        double v;
        if (!(in >> v) || !in.eof() || !std::isfinite(v) || v < editor.minimum || v > editor.maximum ||
            (editor.integral && std::floor(v) != v))
        {
            return fail(L"数字超出范围或格式错误。");
        }
    }
    if (editor.type == Kind::Check && value != L"true" && value != L"false" && value != L"1" && value != L"0")
    {
        return fail(L"开关值应为 true 或 false。");
    }
    if (editor.type == Kind::Choice &&
        std::find(editor.choices.begin(), editor.choices.end(), value) == editor.choices.end())
    {
        return fail(L"请从属性的候选项中选择。");
    }
    if ((editor.type == Kind::Color || editor.type == Kind::ColorList) &&
        !WSColor::Valid(value, editor.type == Kind::ColorList))
    {
        return fail(L"颜色使用 #RRGGBB 或 #AARRGGBB，多色用 | 分隔。");
    }
    if (key == L"widths")
    {
        if (value.back() == L'|')
        {
            return fail(L"最后一列缺少列宽。");
        }
        for (const auto& part : Split(value, L'|'))
        {
            std::wistringstream in(part);
            int width = 0;
            if (!(in >> width) || !in.eof() || width < 36 || width > 2000)
            {
                return fail(L"列宽为 36 至 2000 的整数，用 | 分隔。");
            }
        }
    }
    if (key == L"positions" && tag == L"WSCanvasEditor")
    {
        std::vector<NimRect> positions;
        if (!WSCanvasEditor::ParsePositions(value, positions))
        {
            return fail(L"请按 x,y,宽,高 填写子项坐标，多项用分号分隔。");
        }
    }
    if (key == L"tracks" && !WSLayout::Tracks(value))
    {
        return fail(L"布局尺寸应写成 48|*|2*。");
    }
    if (key == L"anchors")
    {
        if (value.back() == L'|')
        {
            return fail(L"最后一个锚点不能为空。");
        }
        for (const auto& anchor : Split(value, L'|'))
        {
            if (anchor != L"left" && anchor != L"right" && anchor != L"top" && anchor != L"bottom")
            {
                return fail(L"锚点只能是 left、right、top、bottom。");
            }
        }
    }
    if (key == L"basis")
    {
        auto parts = Split(value, L',');
        if (parts.size() != 2 || value.back() == L',')
        {
            return fail(L"请填写参考宽度和高度，例如 800,600。");
        }
        for (const auto& part : parts)
        {
            int n;
            std::wistringstream in(part);
            if (!(in >> n) || !in.eof() || n < 1 || n > 32767)
            {
                return fail(L"参考宽高应为 1 至 32767 的整数。");
            }
        }
    }
    return true;
}
