#include "WSGalleryData.h"
#include "WSGalleryArtwork.h"
#include <cwchar>

using WSArt = WSGalleryArtwork;

// 总览和图表页复用同一组数据，每个视图保留自己的类型和显示范围。
void WSGalleryData::UpdateChart(bool quick)
{
    static const double values[] = {34, 39, 35, 48, 44, 52, 63, 51, 57, 45, 49, 62, 68, 61, 75,
                                    68, 54, 56, 48, 63, 72, 70, 76, 84, 79, 68, 73, 89, 85, 93};
    static const wchar_t* types[] = {L"curve", L"line",    L"area",  L"bar",   L"scatter",
                                     L"pie",   L"heatmap", L"donut", L"radar", L"horizontal",
                                     L"error", L"stacked", L"box",   L"polar", L"bar"};
    static const int quickTypes[] = {2, 1, 3};
    const auto chart = Get<WSChart>(quick ? L"quickChart" : L"plot");
    const auto range = Get<WSRangeSlider>(quick ? L"quickRange" : L"plotRange");
    const int kind = quick ? quickTypes[Get(L"quickType")->selected] : Get(L"chartType")->selected;
    const auto color = quick ? Get<WSColorPicker>(L"quickColor")->Value() : WSArt::accent;
    std::vector<WSSeries> series{{L"系列 A", {}, color, types[kind]}};
    if (!quick && (kind == 0 || kind == 1 || kind == 4 || kind == 11))
    {
        series.push_back({L"系列 B", {}, 0xff0baba0, types[kind]});
    }
    const int first = int(range->Value()), last = int(range->Upper());
    if (kind == 14)
    {
        series[0] = WSChart::Histogram(std::vector<double>(values + first - 1, values + last), 8);
    }
    else if (kind == 13)
    {
        for (int i = 0; i <= 180; ++i)
        {
            series[0].points.push_back({double(i * 2), 1 + .55 * std::cos(i * .034906585 * (3 + first % 5))});
        }
    }
    else if (kind == 12)
    {
        for (int i = first; i <= last; ++i)
        {
            series[0].points.push_back({double(1 + (i - first) % 5), values[i - 1]});
        }
    }
    else if (kind == 5 || kind == 7 || kind == 8 || kind == 9)
    {
        series[0].name = L"分组占比";
        for (int i = first; i <= last; ++i)
        {
            size_t group = size_t(i - first) % 5;
            if (series[0].points.size() <= group)
            {
                series[0].points.push_back({double(group + 1), 0});
            }
            series[0].points[group].y += values[i - 1];
        }
    }
    else if (kind == 6)
    {
        series[0].name = L"分布强度";
        for (int x = first; x <= last; ++x)
        {
            for (int y = 0; y < 12; ++y)
            {
                double level = .5 + .23 * std::sin(.34 * x + .21 * y) + .21 * std::cos(.81 * y - .35 * x);
                series[0].points.push_back({double(x), double(y), level});
            }
        }
    }
    else
    {
        for (int i = first; i <= last; ++i)
        {
            series[0].points.push_back({double(i), values[i - 1], kind == 10 ? 3. + i % 5 : 0.});
            if (series.size() > 1)
            {
                series[1].points.push_back({double(i), values[i - 1] * .61 + 9 * std::sin(.48 * i) + 6});
            }
        }
    }
    chart->Data(std::move(series));
    Notify(L"WSChart    显示范围 " + std::to_wstring(first) + L" – " + std::to_wstring(last));
}

void WSGalleryData::BindCharts()
{
    for (const auto* key : {L"quickType", L"quickRange", L"quickColor"})
    {
        Get(key)->changed = [this](const WSChange&)
        {
            UpdateChart(true);
        };
    }
    for (const auto* key : {L"chartType", L"plotRange"})
    {
        Get(key)->changed = [this](const WSChange&)
        {
            UpdateChart(false);
        };
    }
    for (const auto* key : {L"quickChart", L"plot"})
    {
        auto chart = Get<WSChart>(key);
        chart->theme.line = 0xffe1e8f2;
        chart->theme.muted = 0xff728199;
        chart->theme.tint = 0xffedf2ff;
        chart->changed = [this](const WSChange& e)
        {
            if (e.action == L"point")
            {
                Notify(L"WSChart    " + e.value + L"    已选中第 " + std::to_wstring(e.index + 1) +
                       L" 个数据点");
            }
            if (e.action == L"legend")
            {
                Notify(L"WSChart    切换系列 " + std::to_wstring(e.index + 1) + L" 的可见性");
            }
        };
    }
    Get(L"drag")->changed = [this](const WSChange& e)
    {
        Get<WSChart>(L"plot")->SetDragEnabled(e.index != 0);
        Notify(e.index ? L"draggable = true    拖动平移，Shift 拖动框选"
                       : L"draggable = false    仍可点选和滚轮缩放");
    };
    Get(L"resetChart")->changed = [this](const WSChange&)
    {
        Get<WSChart>(L"plot")->Reset();
        Notify(L"视图已复位");
    };
    Get(L"quickSlider")->changed = [this](const WSChange& e)
    {
        auto value = std::to_wstring(int(e.lower));
        Get(L"quickStat")->Set(L"value", value);
        Get(L"quickRing")->Set(L"value", value);
        Notify(L"WSSlider    任务进度 " + value + L"%");
    };
    UpdateChart(true);
    UpdateChart(false);
    Notify(L"用范围滑块筛选数据，右侧取色器可修改图表颜色");
}

void WSGalleryData::BindTable()
{
    auto grid = Get<WSGridEx>(L"assets");
    grid->theme.line = 0xffd9e1ee;
    grid->theme.tint = 0xffe8eeff;
    std::vector<WSTable::WSRow> rows;
    const wchar_t* kinds[] = {L"矢量图", L"图片", L"文档", L"数据表"};
    const wchar_t* titles[] = {L"界面图标", L"背景插画", L"控件说明", L"调色参数",
                               L"导航符号", L"封面素材", L"交互规范", L"版本清单"};
    const wchar_t* names[] = {L"陈然", L"江月", L"林森", L"周桐", L"李夏"};
    for (int i = 0; i < 32; ++i)
    {
        int progress = i % 3 == 0 ? 100 : 22 + (i * 27) % 73;
        rows.push_back({L"R" + std::to_wstring(1001 + i),
                        std::wstring(titles[i % 8]) + L" 0" + std::to_wstring(i / 8 + 1), kinds[i % 4],
                        names[i % 5], std::to_wstring(progress) + L"%",
                        progress == 100  ? L"已完成"
                        : progress >= 60 ? L"待复核"
                                         : L"进行中"});
    }
    grid->SetRows(std::move(rows));
    grid->paintCell = [](NimCanvas& p, NimRect cell, int row, int column, const std::wstring& label)
    {
        if (row < 0)
        {
            return false;
        }
        if (column == 4)
        {
            wchar_t* end = nullptr;
            auto number = std::wcstol(label.c_str(), &end, 10);
            if (end == label.c_str() || number < 0 || number > 100 || cell.w < 80)
            {
                return false;
            }
            int width = cell.w - 59;
            p.Fill({cell.x + 6, cell.y + cell.h / 2 - 2, width, 5}, 0xffe1e8f2);
            p.Fill({cell.x + 6, cell.y + cell.h / 2 - 2, int(number * width / 100), 5},
                   number == 100 ? 0xff149a8e : WSArt::accent);
            p.Text({cell.Right() - 50, cell.y, 43, cell.h}, label, WSArt::ink, 12, 2);
            return true;
        }
        if (column != 5)
        {
            return false;
        }
        auto ink = label == L"已完成" ? 0xff0b806f : label == L"待复核" ? 0xffb77116 : WSArt::accent;
        WSArt::Circle(p, cell.x + 13, cell.y + cell.h / 2, 4, ink);
        p.Text({cell.x + 24, cell.y, cell.w - 25, cell.h}, label, ink, 13);
        return true;
    };
    grid->changed = [this](const WSChange& e)
    {
        if (e.index < 0)
        {
            return;
        }
        const auto record = L"R" + std::to_wstring(1001 + e.index);
        const auto action = e.action == L"edit" ? L"单元格编辑" : L"选中记录";
        Get<WSLogView>(L"tableLog")->Append({action, record + L"    " + e.value});
        Notify(std::wstring(L"WSGridEx    ") + action + L"    " + record);
    };
    Get(L"tableSearch")->changed = [this](const WSChange& e)
    {
        Get<WSGridEx>(L"assets")->Filter(e.value);
        Notify(L"表格筛选    " + (e.value.empty() ? L"显示全部记录" : e.value));
    };
}

void WSGalleryData::DrawWaves(NimCanvas& p, NimRect r)
{
    auto range = Get<WSRangeSlider>(L"range");
    auto phase = phase_ + Get<WSAdjustSlider>(L"adjust")->Value();
    WSArt::Waves(p, r, Get<WSSlider>(L"amplitude")->Value() / 66., phase,
                 int(Get<WSSpinBox>(L"lines")->Value()), range->Value() * .01, range->Upper() * .01,
                 waveColor_);
}

void WSGalleryData::BindInputs()
{
    Get(L"spinLayout")->changed = [this](const WSChange& e)
    {
        using Layout = WSSpinBox::ButtonLayout;
        Get<WSSpinBox>(L"lines")->SetButtonLayout(e.index == 1 ? Layout::Right : Layout::Sides);
        Notify(e.index == 1 ? L"数值输入    右侧上下箭头" : L"数值输入    左右减加按钮");
    };
    waveColor_ = Get<WSColorPicker>(L"color")->Value();
    Get<WSRenderView>(L"waves")->render = [this](NimCanvas& p, NimRect r)
    {
        DrawWaves(p, r);
    };
    for (auto key : {L"range", L"amplitude", L"adjust", L"lines", L"color", L"ramp"})
    {
        Get(key)->changed = [this, key](const WSChange& e)
        {
            auto control = Get(key);
            if (control->tag == L"WSAdjustSlider" && e.action == L"commit")
            {
                phase_ += e.lower;
            }
            if (auto color = std::dynamic_pointer_cast<WSColor>(control))
            {
                waveColor_ = color->Value();
            }
            Get(L"waves")->Refresh();
            Notify(control->tag + L"    " + e.value);
        };
    }
    for (auto key : {L"date", L"time", L"projectName", L"expression", L"tags", L"multiple", L"steps"})
    {
        Get(key)->changed = [this, key](const WSChange& e)
        {
            Notify(Get(key)->tag + L"    " + e.action + L"    " + e.value);
        };
    }
    Get(L"palette")->changed = [this](const WSChange& e)
    {
        constexpr int pages[] = {Files, Charts, Workspace, Overview};
        if (e.action == L"command" && e.index >= 0 && e.index < 4)
        {
            Show(pages[e.index]);
        }
    };
    Get(L"trail")->changed = [this](const WSChange& e)
    {
        constexpr int pages[] = {Overview, Workspace, Tables};
        if (e.index >= 0 && e.index < 3)
        {
            Show(pages[e.index]);
        }
    };
}

// 切换多文档排列时保留活动页，不更改各图表的数据与缩放。
void WSGalleryData::Arrange(int mode)
{
    static const wchar_t* layouts[] = {L"split", L"tabs", L"tile", L"cascade"};
    if (mode < 0 || mode > 3)
    {
        return;
    }
    auto workspace = Get<WSMdiArea>(L"workspace");
    auto prior = workspace->SaveLayout();
    workspace->RestoreLayout(std::wstring(layouts[mode]) + prior.substr(prior.find(L' ')));
    auto selector = Get(L"layout");
    selector->selected = mode;
    selector->Refresh();
    Notify(L"WSMdiArea    " + selector->items[mode]);
}

void WSGalleryData::BindWorkspace()
{
    Get(L"layout")->changed = [this](const WSChange& e)
    {
        Arrange(e.index);
    };
    Get(L"workspace")->changed = [this](const WSChange& e)
    {
        if (e.action != L"select")
        {
            return;
        }
        const auto layout = Get<WSMdiArea>(L"workspace")->SaveLayout();
        const auto mode = layout.substr(0, layout.find(L' '));
        Get(L"layout")->selected = mode == L"split" ? 0 : mode == L"tabs" ? 1 : mode == L"tile" ? 2 : 3;
        Get(L"layout")->Refresh();
        Notify(L"当前文档    " + Get(L"workspace")->items.at(e.index));
    };
    Get(L"ribbon")->changed = [this](const WSChange& e)
    {
        if (e.action != L"command")
        {
            return;
        }
        if (e.column == 1)
        {
            Arrange(e.index);
        }
        else if (e.index == 2)
        {
            Get<WSChart>(L"workspaceChart")->Reset();
            Get<WSChart>(L"workspaceDetail")->Reset();
            Get<WSMdiArea>(L"workspace")->RestoreLayout(L"split 0 0 0 0 0 1 0.58 0 0 1");
            Get<WSSplitter>(L"divider")->RestoreLayout(L"split 0 0 0 0 0 2 0.23 0.77 0 0 1 2");
            Arrange(0);
        }
        else
        {
            Get<WSMdiArea>(L"workspace")->Reopen(e.index);
            Arrange(1);
        }
    };
    Get(L"clock")->changed = [this](const WSChange& e)
    {
        auto bar = Get(L"workspaceStatus");
        bar->items[2] = L"第 " + std::to_wstring(int(Get<WSTimeline>(L"clock")->Value())) + L" 帧";
        bar->Refresh();
        if (e.action != L"frame")
        {
            Notify(L"WSTimeline    " + bar->items[2]);
        }
    };
    auto layers = Get<WSLayerTree>(L"layers");
    layers->theme.tint = 0xffedf1ff;
    layers->theme.line = 0xffcbd6e6;
    layers->changed = [this](const WSChange& e)
    {
        if (e.index < 0)
        {
            return;
        }
        const bool on = e.value == L"1";
        const auto action = e.action == L"hidden" ? (on ? L"已隐藏" : L"已显示")
                            : e.action == L"lock" ? (on ? L"已锁定" : L"已解锁")
                            : e.action == L"fold" ? (on ? L"已折叠" : L"已展开")
                                                  : L"已选中";
        Notify(L"WSLayerTree    第 " + std::to_wstring(e.index + 1) + L" 行    " + action);
    };
}

void WSGalleryData::SetViewTransform(int command)
{
    auto image = Get<WSImageViewer>(L"navImage");
    if (command == 3)
    {
        auto tabs = Get<WSTabBar>(L"tabs");
        openTabs_.fill(true);
        for (int i = int(openTabs_.size()) - 1; i >= 0; --i)
        {
            tabs->Reopen(i);
        }
        SelectPreview(0);
        Notify(L"全部页签已重新打开");
    }
    else if (command == 2)
    {
        image->Reset();
        Notify(L"已恢复初始缩放");
    }
    else
    {
        auto area = image->Slot(0);
        image->Input({WSInput::Type::Wheel, area.x + area.w / 2, area.y + area.h / 2, command == 0 ? -1 : 1});
        Notify(command == 0 ? L"放大预览" : L"缩小预览");
    }
}

// 切到图像示例时再生成图片，查看代码时不占用这些资源。
void WSGalleryData::PrepareExamples()
{
    if (Get(L"viewMode")->selected != 0)
    {
        return;
    }
    if (page_ == Commands && previews_[0].pixels.empty())
    {
        SelectPreview(0);
    }
    if (page_ == Images && !photosReady_)
    {
        Get<WSImageViewer>(L"image")->Images({WSArt::Landscape(0)});
        std::vector<WSViewer::WSImage> images;
        for (int i = 1; i <= 4; ++i)
        {
            images.push_back(WSArt::Landscape(i));
        }
        Get<WSImageGallery>(L"galleryImages")->Images(std::move(images));
        photosReady_ = true;
    }
}

void WSGalleryData::SelectPreview(int index)
{
    auto& preview = previews_.at(index);
    if (preview.pixels.empty())
    {
        preview = WSArt::Landscape(index);
    }
    std::vector<WSViewer::WSImage> images;
    images.push_back(preview);
    Get<WSImageViewer>(L"navImage")->Images(std::move(images));
}

void WSGalleryData::BindImages()
{
    Get(L"tabs")->changed = [this](const WSChange& e)
    {
        if (e.index < 0 || e.index >= int(openTabs_.size()))
        {
            return;
        }
        auto tabs = Get<WSTabBar>(L"tabs");
        if (e.action == L"select")
        {
            SelectPreview(e.index);
            Notify(L"切换到    " + tabs->items.at(e.index));
        }
        else if (e.action == L"close")
        {
            openTabs_[e.index] = false;
            if (e.index == tabs->selected)
            {
                auto next = std::find(openTabs_.begin(), openTabs_.end(), true);
                if (next == openTabs_.end())
                {
                    Get<WSImageViewer>(L"navImage")->Images({});
                }
                else
                {
                    int index = int(next - openTabs_.begin());
                    tabs->Reopen(index);
                    SelectPreview(index);
                }
            }
            Notify(L"页签已关闭，可点击左侧的“重开页签”恢复");
        }
    };
    for (auto name : {L"commands", L"floating"})
    {
        Get(name)->changed = [this](const WSChange& e)
        {
            SetViewTransform(e.index);
        };
    }
    Get(L"linked")->changed = [this](const WSChange& e)
    {
        Get(L"galleryImages")->Set(L"linked", e.index ? L"true" : L"false");
        Notify(e.index ? L"已开启多图联动" : L"每张图片可以独立缩放和平移");
    };
    Get(L"resetImages")->changed = [this](const WSChange&)
    {
        Get<WSImageViewer>(L"image")->Reset();
        Get<WSImageGallery>(L"galleryImages")->Reset();
        Notify(L"已恢复全部图片视图");
    };
    Get<WSRenderView>(L"view")->render = [](NimCanvas& p, NimRect r)
    {
        WSArt::Waves(p, r, .94, 1.48, 9, .15, .87, 0xff2de3c1);
        p.Fill({r.x + 9, r.y + 8, 137, 27}, 0xff122139);
        p.Text({r.x + 16, r.y + 8, 122, 27}, L"WSRenderView", 0xffd9e4ff, 13);
    };
}

void WSGalleryData::Progress(int value)
{
    const auto amount = std::to_wstring(value);
    for (auto key : {L"stat", L"gauge", L"ring", L"task"})
    {
        Get(key)->Set(L"value", amount);
    }
    Get<WSSlider>(L"progress")->SetRange(value, 0);
    Notify(L"任务进度    " + amount + L"%");
}

void WSGalleryData::BindFeedback()
{
    Get(L"progress")->changed = [this](const WSChange& e)
    {
        if (!cancelled_)
        {
            Progress(int(e.lower));
        }
        else
        {
            Get<WSSlider>(L"progress")->SetRange(0, 0);
        }
    };
    Get(L"task")->changed = [this](const WSChange& e)
    {
        cancelled_ = e.action == L"cancel";
        Get(L"task")->Set(L"failed", cancelled_ ? L"true" : L"false");
        Progress(cancelled_ ? 0 : 68);
        Notify(cancelled_ ? L"示例任务已取消，点击重试可恢复" : L"示例任务已恢复");
    };
    Get(L"notify")->changed = [this](const WSChange& e)
    {
        if (e.index == 1)
        {
            cancelled_ = false;
            Get(L"task")->Set(L"failed", L"false");
            Progress(0);
        }
        auto label = e.index == 0 ? L"这是一条即时消息" : L"任务已重新开始";
        Get(L"toast")->Set(L"text", label);
        Get<WSNotificationCenter>(L"notifications")->Append({label});
        Notify(label);
    };
    Get(L"empty")->changed = [this](const WSChange&)
    {
        Show(Files);
    };
    Get(L"notifications")->changed = [this](const WSChange& e)
    {
        if (e.index >= 0)
        {
            Notify(L"第 " + std::to_wstring(e.index + 1) + L" 条通知已读");
        }
    };
}
