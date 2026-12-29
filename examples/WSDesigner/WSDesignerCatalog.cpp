#include "WSDesigner.h"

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
    static const Spec flow{
        L"自动换行", 400, 168, L"", {{L"layout", L"flow"}, {L"gap", L"8"}, {L"inset", L"8"}}};
    static const Spec form{
        L"表单布局", 360, 240, L"", {{L"layout", L"form"}, {L"gap", L"8"}, {L"labelwidth", L"110"}}};
    static const Spec stack{L"堆叠布局", 420, 220, L"", {{L"layout", L"stack"}, {L"index", L"0"}}};
    static const Spec anchor{L"锚点布局", 400, 240, L"", {{L"layout", L"anchor"}, {L"basis", L"400,240"}}};
    if (type == L"flow")
    {
        return flow;
    }
    if (type == L"form")
    {
        return form;
    }
    if (type == L"stack")
    {
        return stack;
    }
    if (type == L"anchor")
    {
        return anchor;
    }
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
    if (auto* descriptor = WSMetadata::Find(type))
    {
        return *descriptor;
    }
    return IsLayout(type) ? layout : generic;
}

std::wstring WSDesigner::Caption(const std::wstring& field)
{
    return WSMetadata::Caption(field);
}

WSItemDelegate WSDesigner::Delegate(const std::wstring& key, const std::wstring& tag)
{
    return WSMetadata::Editor(key, tag);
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
    auto* info = WSMetadata::Find(tag);
    return IsLayout(tag) || (info && info->container);
}
