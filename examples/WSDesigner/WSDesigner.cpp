#include "WSDesigner.h"
#include <cwctype>
#include <sstream>

void WSDesigner::Bind(WSLookup lookup)
{
    lookup_ = std::move(lookup);
    // 统一在预览树的根节点接收子控件事件，切换对象时不重复绑定。
    previewChanges_ =
        rootLayout_->OnEvent(L"*",
                             [this](WSEvent& event)
                             {
                                 if (mode_ == 1 && event.change && event.action.rfind(L"property:", 0) != 0)
                                 {
                                     Status(event.source.Get(L"name", event.source.tag) + L"    " +
                                            event.action + L"    " + event.change->value.substr(0, 96));
                                 }
                             });
    BindLayout();
    BindFiles();
    BindProperties();
    BindTable();
    BindCanvas();
    BindPalette();
    Get(L"tree")->changed = [this](const WSChange& e)
    {
        if (e.action == L"select" && mode_ != 2)
        {
            Select(e.index);
            if (Current())
            {
                auto index = Active();
                while (page_.items[index].parent >= 0)
                {
                    index = page_.items[index].parent;
                }
                if (Automatic(page_.canvas))
                {
                    viewX_ = viewY_ = 0;
                    return;
                }
                auto r = page_.items[index].rect;
                viewX_ =
                    std::clamp(viewX_, std::max(0, r.Right() - area_.w), std::max(r.x, r.Right() - area_.w));
                viewY_ =
                    std::clamp(viewY_, std::max(0, r.Bottom() - area_.h), std::max(r.y, r.Bottom() - area_.h));
            }
        }
    };
    Get(L"undo")->changed = [this](const WSChange&)
    {
        Step(false);
    };
    Get(L"redo")->changed = [this](const WSChange&)
    {
        Step(true);
    };
    Get(L"remove")->changed = [this](const WSChange&)
    {
        Remove();
    };
    Get(L"view")->changed = [this](const WSChange& e)
    {
        ChangeMode(e.index);
    };
    Get(L"import")->changed = [this](const WSChange&)
    {
        ChangeMode(0);
    };
    Get(L"theme")->changed = [this](const WSChange& e)
    {
        if (e.index >= 0 && e.index < 5)
        {
            WSThemeManager::SetTheme(static_cast<WSThemeType>(e.index));
            Get(L"design")->Refresh();
        }
    };
    Get<WSRenderView>(L"status")->render = [this](NimCanvas& p, NimRect r)
    {
        p.Fill(r, 0xff17233b);
        p.Text(r.Inset(16, 0), status_, 0xffdce7ff, 13);
    };
    Get<WSRenderView>(L"hint")->render = [this](NimCanvas& p, NimRect r)
    {
        auto t = WSThemeManager::Current();
        p.Fill(r, t.surface);
        p.Text(r.Inset(12, 0),
               mode_ == 1 ? L"交互预览    修改只在预览期间生效"
                          : L"拖放添加    ·    框选或 Ctrl 多选后设置布局    ·    双击编辑",
               t.muted, 13);
    };
    Update();
}

WSDesigner::Item* WSDesigner::Current()
{
    return Active() >= 0 && Active() < int(page_.items.size()) ? &page_.items[Active()] : nullptr;
}

std::wstring WSDesigner::NextName(const Page& page)
{
    std::wstring name;
    do
    {
        name = L"item" + std::to_wstring(++serial_);
    } while (std::any_of(page.items.begin(), page.items.end(),
                         [&](const Item& other)
                         {
                             return other.props.at(L"name") == name;
                         }));
    return name;
}

void WSDesigner::Status(const std::wstring& text)
{
    status_ = text;
    Get(L"status")->InvalidatePaint(Get(L"status")->Bounds());
}

void WSDesigner::Save()
{
    if (undo_.size() >= 64)
    {
        undo_.erase(undo_.begin());
    }
    undo_.push_back(page_);
    redo_.clear();
}

void WSDesigner::Step(bool forward)
{
    if (mode_ == 2)
    {
        auto editor = Get<WSCodeEditor>(L"xmlInput");
        if (forward)
        {
            editor->Redo();
        }
        else
        {
            editor->Undo();
        }
        return;
    }
    FinishInline(true);
    auto& source = forward ? redo_ : undo_;
    auto& destination = forward ? undo_ : redo_;
    if (source.empty())
    {
        return;
    }
    destination.push_back(std::move(page_));
    page_ = std::move(source.back());
    source.pop_back();
    Update();
    Status(forward ? L"已重做" : L"已撤销");
}

// 删除父容器时一起移除其子树，并把保留下来的节点指向新的父索引。
void WSDesigner::Remove()
{
    if (!Current() || mode_ != 0)
    {
        return;
    }
    Save();
    int parent = Current()->parent;
    EraseTrack(Active());
    std::vector<Item> next;
    std::vector<int> remap(page_.items.size(), -1);
    for (int i = 0; i < int(page_.items.size()); ++i)
    {
        auto& item = page_.items[i];
        if (i == Active() || (item.parent >= 0 && remap[item.parent] < 0))
        {
            continue;
        }
        if (item.parent >= 0)
        {
            item.parent = remap[item.parent];
        }
        remap[i] = int(next.size());
        next.push_back(std::move(item));
    }
    page_.items.swap(next);
    page_.selected = parent >= 0 ? remap[parent] : std::min(Active(), int(page_.items.size()) - 1);
    Update();
    Status(L"已删除对象，可撤销恢复。");
}

void WSDesigner::Add(const std::wstring& type, NimRect rect, int parent)
{
    const bool preset = WSLayout::Automatic(type);
    if (page_.items.size() >= 2048 || (!preset && !WSMetadata::Find(type)))
    {
        return;
    }
    int depth = 0;
    for (int current = parent; current >= 0; current = page_.items[current].parent)
    {
        ++depth;
    }
    if (depth >= 45)
    {
        return Status(L"容器层级过深，请把控件放到外层。");
    }
    Save();
    Item item{preset ? L"WSCanvasEditor" : type, rect, Definition(type).initial, parent};
    item.props[L"name"] = NextName(page_);
    int added = int(page_.items.size());
    page_.items.push_back(std::move(item));
    auto tree = children_;
    tree[parent + 1].push_back(added);
    tree.emplace_back();
    column_ = 0;
    row_ = -1;
    Reindex(tree, added);
    Status(L"已添加 " + Definition(type).label + L"    " + type);
}

void WSDesigner::Select(int index)
{
    selection_.clear();
    pageSelected_ = false;
    if (index != Active())
    {
        column_ = 0;
        row_ = -1;
    }
    page_.selected = index >= 0 && index < int(page_.items.size()) ? index : -1;
    auto tree = Get<WSGridEx>(L"tree");
    tree->selected = Active();
    tree->ScrollToRow(Active());
    tree->Refresh();
    Describe();
    Get(L"design")->Refresh();
}

void WSDesigner::Update(bool keep)
{
    std::vector<WSTable::WSRow> rows;
    if (!keep || rootLayout_->Properties() != page_.canvas)
    {
        rootLayout_->Configure(page_.canvas);
    }
    selection_.clear();
    destination_ = -2;
    boxing_ = false;
    children_.assign(page_.items.size() + 1, {});
    rectangles_.assign(page_.items.size(), {});
    order_.clear();
    // 在设计模式中按对象名复用控件。离开交互预览时重新载入设计值。
    std::map<std::wstring, Props> nextProperties;
    std::map<std::wstring, std::shared_ptr<WSWidget>> reusable;
    if (keep && mode_ == 0)
    {
        for (auto& control : preview_)
        {
            reusable.emplace(control->Get(L"name"), control);
        }
    }
    preview_.clear();
    inline_ = {};
    grab_ = over_ = -1;
    dragging_ = false;
    for (int i = 0; i < int(page_.items.size()); ++i)
    {
        auto& item = page_.items[i];
        children_[item.parent + 1].push_back(i);
        int depth = 0;
        for (int parent = item.parent; parent >= 0; parent = page_.items[parent].parent)
        {
            ++depth;
        }
        const auto label = item.tag == L"WSCanvasEditor" && Automatic(item.props)
                               ? Definition(item.props.at(L"layout")).label
                               : Definition(item.tag).label;
        rows.push_back({std::wstring(depth * 3, L' ') + item.props.at(L"name") + L"  ·  " + label});
        auto found = reusable.find(item.props.at(L"name"));
        auto control = found != reusable.end() && found->second->tag == item.tag ? found->second
                                                                                 : WSWidget::Create(item.tag);
        if (!control)
        {
            control = WSWidget::Create(item.tag == L"Button" ? L"WSButton" : L"WSRenderView");
        }
        auto props = item.props;
        props[L"defer"] = L"true";
        // 运行期可能补充默认属性，只比较原始设计值，避免重复配置同一对象。
        auto entry = previewProperties_.find(item.props.at(L"name"));
        if (found == reusable.end() || found->second != control || entry == previewProperties_.end() ||
            entry->second != props)
        {
            control->Configure(props);
        }
        nextProperties.emplace(item.props.at(L"name"), std::move(props));
        control->SetEventParent(item.parent < 0 ? rootLayout_ : preview_[item.parent]);
        preview_.push_back(std::move(control));
    }
    previewProperties_.swap(nextProperties);
    Get<WSGridEx>(L"tree")->SetRows(std::move(rows));
    if (keep)
    {
        Get(L"tree")->selected = Active();
        Get<WSGridEx>(L"tree")->ScrollToRow(Active());
        Describe(true);
        Get(L"design")->Refresh();
    }
    else
    {
        Select(Active());
    }
}

std::vector<std::wstring> WSDesigner::Split(const std::wstring& value, wchar_t separator)
{
    std::vector<std::wstring> parts;
    if (value.empty())
    {
        return parts;
    }
    size_t start = 0;
    for (;;)
    {
        auto end = value.find(separator, start);
        parts.push_back(value.substr(start, end - start));
        if (end == std::wstring::npos)
        {
            break;
        }
        start = end + 1;
    }
    return parts;
}

std::wstring WSDesigner::Join(const std::vector<std::wstring>& parts, wchar_t separator)
{
    std::wstring result;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        if (i)
        {
            result += separator;
        }
        result += parts[i];
    }
    return result;
}

int WSDesigner::Integer(const std::wstring& value, int fallback)
{
    std::wistringstream in(value);
    int number;
    if (in >> number && in.eof())
    {
        return number;
    }
    return fallback;
}
