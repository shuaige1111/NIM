#include "WSGalleryData.h"
#include "WSGalleryArtwork.h"

void WSGalleryData::BindExtensions()
{
    Get(L"themes")->changed = [this](const WSChange& event)
    {
        if (event.index < 0 || event.index > 4)
        {
            return;
        }
        WSThemeManager::SetTheme(static_cast<WSThemeType>(event.index));
        auto nav = Get(L"navigation");
        nav->theme = {0xff203552, 0xff122139, 0xff28425d, 0xffdfebff, 0xffb1c1db, 0xff70edda,
                      0xff29446b, 0xffef7380, 0xffffbd58, 31,         14,         6};
        for (auto name : {L"catalog", L"catalogMode", L"lookup"})
        {
            Get(name)->theme = nav->theme;
        }
        Get(L"lookup")->theme.font = 12;
        Get(L"pages")->theme.surface = WSGalleryArtwork::paper;
        Get(L"presentation")->theme.surface = WSGalleryArtwork::paper;
        Notify(L"当前主题    " + event.value);
    };
    auto action = std::make_shared<WSCommand>(
        [this]
        {
            Notify(L"WSCommand    按钮和快捷键 Ctrl+J 共用同一条命令");
        });
    Get(L"sampleButton")->BindCommand(action);
    Get(L"starAction")->BindCommand(action);
    WSShortcutManager::Bind(L"Ctrl+J", action);
    Get(L"sampleToggle")->changed = [this, action](const WSChange& event)
    {
        action->Enable(!event.index);
        Notify(action->Enabled() ? L"运行命令已启用" : L"两个按钮及快捷键已同时禁用");
    };
    Get(L"docsLink")->changed = [this](const WSChange&)
    {
        Show(Icons);
    };
    for (auto name : {L"popup", L"msg", L"dialogDemo", L"pop", L"teach", L"demoMenu", L"splitAction", L"stars",
                      L"views", L"complete", L"treeSelect", L"cascade", L"calendar", L"hotkey"})
    {
        subscriptions_.push_back(Get(name)->Subscribe(
            [this, name](const WSChange& e)
            {
                Notify(Get(name)->tag + L"    " + e.action + L"    " + e.value);
            }));
    }
    auto form = Get<WSForm>(L"form");
    for (auto name : {L"ip", L"mask", L"unit"})
    {
        form->Field(name, Get(name));
    }
    Get(L"validate")->changed = [this, form](const WSChange&)
    {
        if (form->Validate())
        {
            Notify(L"校验通过    " + Get(L"ip")->text + L"    " + Get(L"unit")->text + L" mm");
        }
        else
        {
            const auto& first = *form->Errors().begin();
            Notify(first.first + L"    " + first.second);
        }
    };
    Get(L"restoreDock")->changed = [this](const WSChange&)
    {
        Get<WSDockManager>(L"docks")->Configure({{L"items", L"节点列表|流程图|布局画布"},
                                                 {L"edges", L"left|center|center"},
                                                 {L"panelsize", L"164"},
                                                 {L"index", L"1"}});
        Notify(L"面板布局已还原，节点数据保持不变");
    };
    Get(L"addNode")->changed = [this](const WSChange&)
    {
        int n = ++nodeSerial_;
        Get<WSNodeEditor>(L"graph")->Add({L"N" + std::to_wstring(n), L"节点 " + std::to_wstring(n),
                                          60. + (n % 3) * 175, 220. + (n % 4) * 24});
        Get<WSDockManager>(L"docks")->Dock(1, WSDockManager::Edge::Center);
        UpdateNodes();
    };
    Get(L"graph")->changed = [this](const WSChange& event)
    {
        if (event.action == L"remove")
        {
            UpdateNodes();
        }
        Notify(L"WSNodeEditor    " + event.action + L"    " + event.value);
    };
    Get(L"nodeList")->changed = [this](const WSChange& event)
    {
        if (event.index >= 0)
        {
            Get(L"graph")->selected = event.index;
            Get(L"graph")->Refresh();
        }
    };
    UpdateNodes();
    BindModels();
    BindIcons();
}

void WSGalleryData::UpdateNodes()
{
    std::vector<WSTable::WSRow> nodes;
    for (auto& entry : Get<WSNodeEditor>(L"graph")->Nodes())
    {
        nodes.push_back({entry.title});
    }
    Get<WSGridEx>(L"nodeList")->SetRows(std::move(nodes));
}

void WSGalleryData::BindModels()
{
    using Kind = WSItemDelegate::Kind;
    records_ = std::make_shared<WSTableModel>();
    records_->Reset({{L"1", {L"接口说明", L"true", L"75", L"待复核"}},
                     {L"2", {L"素材目录", L"false", L"35", L"进行中"}},
                     {L"3", {L"主题样式", L"true", L"100", L"已完成"}}});
    auto proxy = std::make_shared<WSSortFilterModel>();
    proxy->Source(records_);
    auto grid = Get<WSGridEx>(L"modelGrid");
    grid->SetModel(proxy);
    grid->SetColumnDelegate(1, {Kind::Check});
    grid->SetColumnDelegate(2, {Kind::Progress});
    grid->SetColumnDelegate(3, {Kind::Choice, {L"待复核", L"进行中", L"已完成"}});
    auto props = Get<WSPropertyGrid>(L"props");
    props->SetRowDelegate(0, {Kind::Check});
    props->SetRowDelegate(1, {Kind::Color, {L"#465FD2", L"#119F92", L"#DC7C32", L"#D84F61"}});
    props->SetRowDelegate(2, {Kind::Choice, {L"曲线", L"柱状", L"面积"}});
    props->SetRowDelegate(3, {Kind::Number});
    props->SetRowDelegate(4, {Kind::Date});
    Get(L"addRecord")->changed = [this](const WSChange&)
    {
        auto n = std::to_wstring(records_->Size() + 1);
        records_->Append({n, {L"记录 " + n, L"true", L"0", L"进行中"}});
        Notify(L"已添加记录 " + n);
    };
    Get(L"reorder")->changed = [this, proxy](const WSChange&)
    {
        proxy->Sort(-1);
        std::vector<WSRecord> rows;
        for (size_t i = records_->Size(); i > 0; --i)
        {
            rows.push_back(records_->At(i - 1));
        }
        records_->Reset(std::move(rows));
        Notify(L"已反转数据顺序，按记录标识恢复选择");
    };
    for (auto key : {L"props", L"modelGrid"})
    {
        Get(key)->changed = [this, key](const WSChange& e)
        {
            Notify(Get(key)->tag + L"    " + e.action + L"    " + e.value);
        };
    }
}

void WSGalleryData::BindIcons()
{
    icons_ = WSPainter::Icons();
    Get(L"iconQuery")->changed = [this](const WSChange& e)
    {
        icons_.clear();
        for (auto& name : WSPainter::Icons())
        {
            if (name.find(e.value) != std::wstring::npos)
            {
                icons_.push_back(name);
            }
        }
        iconStart_ = 0;
        Get(L"iconSheet")->Refresh();
        Get(L"iconCount")->Refresh();
    };
    Get<WSRenderView>(L"iconSheet")->render = [this](NimCanvas& p, NimRect r)
    {
        const int cols = std::max(1, r.w / 125), rows = std::max(1, r.h / 88);
        iconPage_ = cols * rows;
        iconCells_.clear();
        auto t = WSThemeManager::Current();
        p.Fill(r, t.surface);
        for (int i = 0; i < iconPage_ && i + iconStart_ < int(icons_.size()); ++i)
        {
            auto name = icons_[i + iconStart_];
            NimRect cell{r.x + (i % cols) * r.w / cols, r.y + (i / cols) * r.h / rows, r.w / cols, r.h / rows};
            iconCells_.push_back(cell);
            WSPainter::RoundRect(p, cell.Inset(4, 4), 8, t.panel);
            WSPainter::Icon(p, {cell.x + cell.w / 2 - 14, cell.y + 16, 28, 28}, name, t.accent);
            p.Text({cell.x + 6, cell.y + 50, cell.w - 12, 26}, name, t.ink, 12, 1);
        }
        if (icons_.empty())
        {
            p.Text(r, L"没有匹配的图标", t.muted, 14, 1);
        }
    };
    Get<WSRenderView>(L"iconSheet")->input = [this](const WSInput& e)
    {
        if (e.Click())
        {
            for (size_t i = 0; i < iconCells_.size() && i + iconStart_ < icons_.size(); ++i)
            {
                if (iconCells_[i].Has(e.x, e.y))
                {
                    auto name = icons_[i + iconStart_];
                    Get(L"chosenIcon")->Set(L"icon", name);
                    Get(L"iconPreview")->Set(L"icon", name);
                    Get(L"iconPreview")->Set(L"text", name);
                    if (auto copy = Get(L"iconSheet")->copy)
                    {
                        copy(name);
                        Notify(L"已复制图标名称    " + name);
                    }
                    break;
                }
            }
        }
        return true;
    };
    for (auto key : {L"prevIcons", L"nextIcons"})
    {
        Get(key)->changed = [this, key](const WSChange&)
        {
            int next = iconStart_ + (std::wstring_view(key) == L"prevIcons" ? -iconPage_ : iconPage_);
            if (next >= 0 && next < int(icons_.size()))
            {
                iconStart_ = next;
                Get(L"iconSheet")->Refresh();
                Get(L"iconCount")->Refresh();
            }
        };
    }
    Get<WSRenderView>(L"iconCount")->render = [this](NimCanvas& p, NimRect r)
    {
        auto t = WSThemeManager::Current();
        p.Fill(r, t.surface);
        p.Text(r,
               L"第 " + std::to_wstring(icons_.empty() ? 0 : iconStart_ + 1) + L" – " +
                   std::to_wstring(std::min(int(icons_.size()), iconStart_ + iconPage_)) + L" 项    /    共 " +
                   std::to_wstring(icons_.size()) + L" 项",
               t.muted, 13, 2);
    };
}

void WSGalleryData::BindDocuments()
{
    const std::wstring original = LR"cpp(// 预览参数
int size = 12;
bool visible = true;

if (visible)
{
    Draw(size);
}

)cpp";
    const std::wstring edited = LR"cpp(// 预览参数
int size = 16;
bool visible = true;

if (visible)
{
    Draw(size);
    Refresh();
}

)cpp";
    auto preview = [this, original](const std::wstring& value)
    {
        auto diff = Get<WSDiffViewer>(L"diff");
        diff->Compare(original, value);
        Get<WSReportViewer>(L"report")->SetPages({L"修改摘要\n\n差异行数    " +
                                                      std::to_wstring(diff->Changes()) + L"\n文本长度    " +
                                                      std::to_wstring(value.size()) + L"\n\n翻页查看原文。",
                                                  original, value});
    };
    auto editor = Get<WSCodeEditor>(L"codeEdit");
    editor->SetText(edited);
    preview(edited);
    editor->changed = [preview](const WSChange& e)
    {
        if (e.action == L"change")
        {
            preview(e.value);
        }
    };
    Get(L"resetText")->changed = [this, edited, preview](const WSChange&)
    {
        Get<WSCodeEditor>(L"codeEdit")->SetText(edited);
        preview(edited);
    };
    Get(L"undoText")->changed = [this](const WSChange&)
    {
        Get<WSCodeEditor>(L"codeEdit")->Undo();
    };
    Get(L"nextDiff")->changed = [this](const WSChange&)
    {
        if (!Get<WSDiffViewer>(L"diff")->Next())
        {
            Notify(L"两段文本相同");
        }
    };
    Get(L"explorer")->changed = [this](const WSChange& e)
    {
        Notify(e.value);
    };
}

void WSGalleryData::BindSchedule()
{
    auto map = Get<WSMinimap>(L"timelineMap");
    auto plan = Get<WSGanttChart>(L"plan");
    const auto initial = plan->Tasks();
    auto move = [this](double position)
    {
        auto start = std::clamp(position, 0., 15.);
        Get<WSGanttChart>(L"plan")->SetRange(start, start + 15);
        Get<WSMinimap>(L"timelineMap")->SetViewport(start / 30, 0, .5, 1);
    };
    map->preview = [this](NimCanvas& p, NimRect r)
    {
        auto chart = Get<WSGanttChart>(L"plan");
        auto& tasks = chart->Tasks();
        const int step = std::max(1, (r.h - 8) / std::max(1, int(tasks.size())));
        for (size_t i = 0; i < tasks.size(); ++i)
        {
            auto& task = tasks[i];
            int x = int(r.w * task.start / 30);
            p.Fill({r.x + x, r.y + 5 + step * int(i), int(r.w * task.end / 30) - x, std::max(1, step - 3)},
                   chart->theme.accent);
        }
    };
    map->moved = [move](double x, double, double, double)
    {
        move(30 * x);
    };
    plan->changed = [this](const WSChange& e)
    {
        Notify(e.value + L"    第 " + std::to_wstring(int(e.lower)) + L" 天到第 " +
               std::to_wstring(int(e.upper)) + L" 天");
        Get(L"timelineMap")->Refresh();
    };
    Get(L"scaleDays")->changed = [move](const WSChange& e)
    {
        move(e.lower - 7.5);
    };
    Get(L"resetSchedule")->changed = [this, initial, move](const WSChange&)
    {
        Get<WSGanttChart>(L"plan")->SetTasks(initial);
        Get<WSRuler>(L"scaleDays")->SetMarker(6);
        move(0);
    };
}
