#include "WSGalleryData.h"
#include "WSGalleryArtwork.h"
#include <sstream>

// 每组片段使用相同的控件名，方便先复制布局再接上对应事件。
std::wstring WSGalleryData::Example() const
{
    struct WSExample
    {
        const wchar_t* xml;
        const wchar_t* cpp;
    };
    // clang-format off
    static const WSExample examples[] = {
        // 控件总览
        {
            LR"xml(<VBox childmargin="12">
  <WSSegmented name="renderer" height="32" items="Skia|系统原生" />
  <WSChart name="trend" type="area" draggable="false"
           data="1:5,2:7,3:4,4:8,5:6,6:12,7:9" />
  <WSRangeSlider name="range" height="36" min="1" max="7"
                 lower="1" upper="7" mingap="1" />
</VBox>)xml",
            LR"cpp(// 引入 duilib/Portable/Renderer.h，在界面线程切换。
using Backend = WSRenderer::Backend;
auto selector = Get<WSSegmented>(L"renderer");
selector->selected = WSRenderer::Current() == Backend::Skia ? 0 : 1;
selector->changed = [this](const WSChange& e)
{
    WSRenderer::SetBackend(e.index == 0 ? Backend::Skia : Backend::Native);
    auto control = Get<WSSegmented>(L"renderer");
    control->selected = WSRenderer::Current() == Backend::Skia ? 0 : 1;
    control->Refresh();
};

auto chart = Get<WSChart>(L"trend");
auto range = Get<WSRangeSlider>(L"range");

// 拖动过程中实时更新横轴，纵轴保持不变。
range->changed = [chart](const WSChange& e)
{
    chart->SetView({e.lower, e.upper, 0, 14});
};)cpp"
        },
        // 图表与数据
        {
            LR"xml(<VBox childmargin="12">
  <WSChart name="plot" names="系列 A|系列 B"
           types="curve|line" draggable="false"
           data="4,7,5,8,9;3,4,6,4,5" />
  <WSSwitch name="drag" height="36"
            text="允许拖动" checked="false" />
</VBox>)xml",
            LR"cpp(auto plot = Get<WSChart>(L"plot");
auto drag = Get<WSSwitch>(L"drag");

// 控制平移和 Shift 框选，不影响点选与滚轮缩放。
drag->changed = [plot](const WSChange& e)
{
    plot->SetDragEnabled(e.index != 0);
};)cpp"
        },
        // 工作区布局
        {
            LR"xml(<VBox childmargin="12">
  <WSSegmented name="switchDoc" height="34" items="总览|明细" />
  <WSMdiArea name="workspace" items="总览|明细"
             layout="tabs" closable="true">
    <WSChart type="area" data="2,3,5,4" />
    <WSChart type="bar" data="2,7,3,5" />
  </WSMdiArea>
</VBox>)xml",
            LR"cpp(auto workspace = Get<WSMdiArea>(L"workspace");
auto command = Get<WSSegmented>(L"switchDoc");

// 已经关闭的文档会重新打开，其他文档保留原来的状态。
command->changed = [workspace](const WSChange& e)
{
    workspace->Reopen(e.index);
};)cpp"
        },
        // 表格与列表
        {
            LR"xml(<VBox childmargin="12">
  <WSSearchBox name="query" height="36" placeholder="搜索资源" />
  <WSGridEx name="rows" items="编号|名称|状态"
            widths="80|200|120" frozen="1" editable="true"
            rows="01|文档|就绪;02|插图|待复核" />
</VBox>)xml",
            LR"cpp(auto table = Get<WSGridEx>(L"rows");
auto query = Get<WSSearchBox>(L"query");

// 输入和清空都立刻生效，过滤不会改写原始行。
query->changed = [table](const WSChange& e)
{
    table->Filter(e.value);
};)cpp"
        },
        // 数值与颜色
        {
            LR"xml(<VBox childmargin="12">
  <WSRenderView name="preview" />
  <WSSpinBox name="lines" value="14" buttonlayout="right" height="36" />
  <WSColorPicker name="color" height="120"
                 colors="#4359D3|#12B4A8|#F4B945" />
</VBox>)xml",
            LR"cpp(auto lines = Get<WSSpinBox>(L"lines");
lines->SetButtonLayout(WSSpinBox::ButtonLayout::Right);
auto picker = Get<WSColorPicker>(L"color");
auto preview = Get<WSRenderView>(L"preview");

preview->render = [picker](NimCanvas& canvas, NimRect area)
{
    canvas.Fill(area, picker->Value());
};
std::weak_ptr<WSRenderView> target = preview;
picker->changed = [target](const WSChange&)
{
    if (auto view = target.lock())
    {
        view->Refresh();
    }
};)cpp"
        },
        // 输入与选择
        {
            LR"xml(<VBox childmargin="12">
  <WSDateRangePicker name="date" height="216" density="compact" />
  <WSTimePicker name="time" height="72" density="compact"
                text="09:30:00" />
  <WSClearEdit name="period" height="36" />
</VBox>)xml",
            LR"cpp(auto date = Get<WSDateRangePicker>(L"date");
auto period = Get<WSClearEdit>(L"period");

// 第一次单击只是预览，选完起止日期以后再回填。
date->changed = [period](const WSChange& e)
{
    if (e.action == L"commit")
    {
        period->Set(L"text", e.value);
    }
};)cpp"
        },
        // 导航与命令
        {
            LR"xml(<VBox childmargin="12">
  <WSFloatingToolbar name="toolbar" height="36"
                     items="打开概览|打开详情" />
  <WSTabBar name="tabs" height="36"
            items="概览|详情" closable="true" />
</VBox>)xml",
            LR"cpp(auto tabs = Get<WSTabBar>(L"tabs");
auto toolbar = Get<WSFloatingToolbar>(L"toolbar");

toolbar->changed = [tabs](const WSChange& e)
{
    if (e.action == L"command")
    {
        tabs->Reopen(e.index);
    }
};)cpp"
        },
        // 状态与反馈
        {
            LR"xml(<VBox childmargin="12">
  <WSProgressRing name="ring" height="112" value="68"
                  accent="#119F92" />
  <WSSlider name="progress" height="36" value="68" unit="%" />
</VBox>)xml",
            LR"cpp(auto ring = Get<WSProgressRing>(L"ring");
auto slider = Get<WSSlider>(L"progress");

// 此处滑块步长为 1，事件值是当前进度的整数字符串。
slider->changed = [ring](const WSChange& e)
{
    ring->Set(L"value", e.value);
};)cpp"
        },
        // 图像与视口
        {
            LR"xml(<VBox childmargin="12">
  <WSSwitch name="linked" text="联动缩放" height="36"
            checked="true" />
  <WSImageGallery name="photos" columns="2" linked="true"
                  theme="dark" />
</VBox>)xml",
            LR"cpp(auto photos = Get<WSImageGallery>(L"photos");
auto linked = Get<WSSwitch>(L"linked");

// 实际项目中替换为解码后的预乘 BGRA 像素。
WSViewer::WSImage image{2, 2, {0xff4257cf, 0xff10adab, 0xfff2b850, 0xffe15b73}, L"色样"};
photos->Images({image, image});
linked->changed = [photos](const WSChange& e)
{
    photos->Set(L"linked", e.value);
};)cpp"
        },
        // 文件与目录
        {
            LR"xml(<VBox childmargin="12">
  <WSFilePicker name="file" height="42" title="打开图片"
                extensions="jpg;jpeg;png" />
  <WSDirectoryPicker name="folder" height="42" title="选择文件夹" />
  <WSClearEdit name="path" height="36" />
  <WSFileDrop name="drop" height="92" />
</VBox>)xml",
            LR"cpp(auto path = Get<WSClearEdit>(L"path");

// 用户确认后才更新结果。取消选择时保留原来的路径。
auto accept = [path](const WSChange& e)
{
    if (e.action == L"pick")
    {
        path->Set(L"text", e.value);
    }
};
Get<WSFilePicker>(L"file")->changed = accept;
Get<WSDirectoryPicker>(L"folder")->changed = accept;
Get<WSFileDrop>(L"drop")->changed = accept;

// 其他按钮的事件也可以调用文件选择窗口。
// Get<WSFilePicker>(L"file")->Browse();)cpp"
        },
        {
            LR"xml(<WSButton name="apply" icon="check" text="应用"
          appearance="primary" height="38" />)xml",
            LR"cpp(auto button = Get<WSButton>(L"apply");
auto action = std::make_shared<WSCommand>(
    [this]
    {
        Notify(L"已应用");
    });
button->BindCommand(action);
WSShortcutManager::Bind(L"Ctrl+J", action);)cpp"
        },
        {
            LR"xml(<WSForm name="editor">
  <WSFormItem text="地址">
    <WSIPAddressEdit required="true" name="ip" />
  </WSFormItem>
</WSForm>)xml",
            LR"cpp(auto form = Get<WSForm>(L"editor");
form->Field(L"address", Get(L"ip"));
if (!form->Validate())
{
    Notify(form->Errors().begin()->second);
})cpp"
        },
        {
            LR"xml(<WSGridEx name="records" items="项目|启用" editable="true" />)xml",
            LR"cpp(auto model = std::make_shared<WSTableModel>();
model->Append({L"101", {L"示例项目", L"true"}});
auto table = Get<WSGridEx>(L"records");
table->SetModel(model);
table->SetColumnDelegate(1, {WSItemDelegate::Kind::Check});)cpp"
        },
        {
            LR"xml(<WSDockManager items="列表|画布" edges="left|center">
  <WSGridEx items="节点" rows="输入;输出" />
  <WSNodeEditor name="nodes" />
</WSDockManager>)xml",
            LR"cpp(auto graph = Get<WSNodeEditor>(L"nodes");
graph->Add({L"A", L"输入", 32, 40});
graph->Add({L"B", L"输出", 245, 128});
graph->Connect(L"A", L"B");)cpp"
        },
        {
            LR"xml(<WSIcon name="icon" icon="folder" size="32" height="48" />)xml",
            LR"cpp(auto icon = Get<WSIcon>(L"icon");
icon->Set(L"icon", L"star");
icon->Set(L"accent", L"#465FD2");)cpp"
        },
        {
            LR"xml(<VBox>
  <WSCodeEditor name="editor" />
  <WSDiffViewer name="diff" />
</VBox>)xml",
            LR"cpp(auto editor = Get<WSCodeEditor>(L"editor");
auto diff = Get<WSDiffViewer>(L"diff");
editor->SetText(L"int index = 0;");
editor->changed = [diff](const WSChange& event)
{
    if (event.action == L"change")
    {
        diff->Compare(L"int index = 0;", event.value);
    }
};)cpp"
        },
        {
            LR"xml(<VBox>
  <WSRuler min="0" max="30" height="38" />
  <WSGanttChart name="plan" editable="true" />
  <WSMinimap name="map" viewheight="1" height="56" />
</VBox>)xml",
            LR"cpp(auto chart = Get<WSGanttChart>(L"plan");
chart->SetTasks({{L"原型", 2, 7, 0.9}, {L"设计", 6, 13, 0.4}});
chart->SetRange(0, 15);
Get<WSMinimap>(L"map")->moved =
    [chart](double x, double, double width, double)
    {
        chart->SetRange(30 * x, 30 * (x + width));
    };)cpp"
        },
    };
    // clang-format on
    static_assert(std::size(examples) == Schedule + 1);
    const auto& sample = examples[page_];
    return cpp_ ? sample.cpp : sample.xml;
}

// 行号和提示只参与绘制，剪贴板中保留原始的缩进与换行。
void WSGalleryData::DrawCode(NimCanvas& p, NimRect r)
{
    using WSArt = WSGalleryArtwork;
    const auto label = cpp_ ? L"    /    C++" : L"    /    XML";
    p.Fill(r, WSArt::navy);
    p.Fill({r.x, r.y, r.w, 54}, 0xff1c304e);
    p.Text({r.x + 22, r.y, r.w - 220, 54}, Get(L"navigation")->items.at(page_) + label, WSArt::white, 15, 0,
           true);
    copyArea_ = {r.Right() - 129, r.y + 11, 110, 32};
    p.Fill(copyArea_, WSArt::accent);
    p.Text(copyArea_, L"复制代码", WSArt::white, 13, 1, true);
    p.Text({r.Right() - 214, r.y, 72, 54}, L"Ctrl + C", 0xffb2c3df, 12, 2);

    const auto code = Example();
    const int count = 1 + int(std::count(code.begin(), code.end(), L'\n'));
    const int step = std::clamp((r.h - 128) / count, 18, 30);
    int number = 1, y = r.y + 73;
    std::wistringstream lines(code);
    for (std::wstring line; std::getline(lines, line); ++number, y += step)
    {
        p.Text({r.x + 12, y, 30, step}, std::to_wstring(number), 0xff849ab9, 13, 2);
        size_t start = line.find_first_not_of(L' ');
        if (start == std::wstring::npos)
        {
            continue;
        }
        int left = r.x + 64 + int(start) * 8;
        const bool comment = line.compare(start, 2, L"//") == 0;
        while (start < line.size())
        {
            const bool quoted = line[start] == L'"';
            auto end = comment ? line.size() : line.find(L'"', start + size_t(quoted));
            if (end == std::wstring::npos)
            {
                end = line.size();
            }
            else if (quoted)
            {
                ++end;
            }
            auto part = line.substr(start, end - start);
            const int width = p.Width(part, 15);
            const auto color = comment ? 0xff91a8c8 : quoted ? 0xff83e5cd : 0xffd4defd;
            p.Text({left, y, width + 2, step}, part, color, 15);
            left += width;
            start = end;
        }
    }
    const auto hint = cpp_
                          ? L"Get<T> 按 XML 的 name 取得控件，封装方式见 WSGalleryData.h 和两个平台的入口文件。"
                          : L"将片段放到窗口布局中。切换到「C++ 事件」查看同名控件的绑定方式。";
    p.Fill({r.x + 22, r.Bottom() - 61, r.w - 44, 1}, 0xff32476a);
    p.Text({r.x + 24, r.Bottom() - 55, r.w - 48, 42}, hint, 0xffb4c5e1, 13);
}
