#include "WSDesigner.h"
#include <numeric>

void WSDesigner::BindLayout()
{
    Get(L"layoutPage")->changed = [this](const WSChange&)
    {
        SelectPage();
    };
    for (const auto& command : std::map<std::wstring, std::wstring>{
             {L"layoutRow", L"horizontal"}, {L"layoutColumn", L"vertical"}, {L"layoutGrid", L"grid"}})
    {
        Get(command.first.c_str())->changed = [this, mode = command.second](const WSChange&)
        {
            ApplyLayout(mode);
        };
    }
    Get(L"layoutFree")->changed = [this](const WSChange&)
    {
        BreakLayout();
    };
    Get(L"layoutPrevious")->changed = [this](const WSChange&)
    {
        MoveItem(-1);
    };
    Get(L"layoutNext")->changed = [this](const WSChange&)
    {
        MoveItem(1);
    };
}

bool WSDesigner::Automatic(const Props& props)
{
    auto it = props.find(L"layout");
    return it != props.end() &&
           (it->second == L"horizontal" || it->second == L"vertical" || it->second == L"grid");
}

bool WSDesigner::Managed(int index) const
{
    int parent = page_.items[index].parent;
    return parent < 0 ? Automatic(page_.canvas)
                      : page_.items[parent].tag != L"WSCanvasEditor" || Automatic(page_.items[parent].props);
}

void WSDesigner::SelectPage()
{
    if (mode_ != 0)
    {
        return Status(L"请先切换到设计模式。");
    }
    Select(-1);
    pageSelected_ = true;
    Describe();
    Status(L"整页布局    可设置窗口尺寸、排列、间距、内边距、列数和尺寸权重。");
}

std::wstring WSDesigner::PageValue(const std::wstring& key) const
{
    if (key == L"windowwidth" || key == L"windowheight")
    {
        bool width = key == L"windowwidth";
        if (page_.window && page_.window->count(L"size"))
        {
            auto size = Split(page_.window->at(L"size"), L',');
            if (size.size() == 2)
            {
                return size[width ? 0 : 1];
            }
        }
        return std::to_wstring(width ? std::max(320, area_.w) : std::max(240, area_.h));
    }
    auto it = page_.canvas.find(key);
    if (it != page_.canvas.end())
    {
        return it->second;
    }
    return key == L"layout"    ? L"free"
           : key == L"columns" ? L"2"
           : key == L"gap"     ? L"8"
           : key == L"inset"   ? L"0"
                               : L"";
}

bool WSDesigner::ValidTracks(const std::wstring& value)
{
    if (value.empty())
    {
        return true;
    }
    for (auto token : Split(value, L'|'))
    {
        if (token == L"*")
        {
            continue;
        }
        if (!token.empty() && token.back() == L'*')
        {
            token.pop_back();
        }
        int n = Integer(token, -1);
        if (n < 1 || n > 32767)
        {
            return false;
        }
    }
    return true;
}

bool WSDesigner::ApplyPage(const std::wstring& key, const std::wstring& value)
{
    if (std::find(fields_.begin(), fields_.end(), key) == fields_.end())
    {
        return false;
    }
    if (value == PageValue(key))
    {
        return true;
    }
    if (key == L"layout")
    {
        if (value != L"free" && value != L"horizontal" && value != L"vertical" && value != L"grid")
        {
            return false;
        }
        if (value == L"free")
        {
            BreakLayout();
        }
        else
        {
            ApplyLayout(value);
        }
        return true;
    }
    auto spec = Delegate(key, L"WSCanvasEditor");
    int number = Integer(value, -1);
    if (key == L"tracks"
            ? !ValidTracks(value)
            : number < spec.minimum || number > spec.maximum || (key == L"columns" && number > 256))
    {
        Status(L"请检查尺寸，权重示例为 48|*|2*。");
        return false;
    }
    Save();
    if (key == L"windowwidth" || key == L"windowheight")
    {
        auto width = key == L"windowwidth" ? value : PageValue(L"windowwidth");
        auto height = key == L"windowheight" ? value : PageValue(L"windowheight");
        if (!page_.window)
        {
            page_.window = Props{};
        }
        (*page_.window)[L"size"] = width + L"," + height;
    }
    else if (value.empty())
    {
        page_.canvas.erase(key);
    }
    else
    {
        page_.canvas[key] = value;
    }
    rootLayout_->Configure(page_.canvas);
    Describe(true);
    Get(L"design")->Refresh();
    return true;
}

// 先按照新的树顺序重新编号，再替换原文档。整棵子树随父控件一起移动。
void WSDesigner::Reindex(const std::vector<std::vector<int>>& tree, int selected)
{
    std::vector<Item> next;
    next.reserve(page_.items.size());
    int active = -1;
    auto append = [&](auto&& self, int oldParent, int newParent) -> void
    {
        for (int i : tree[oldParent + 1])
        {
            int index = int(next.size());
            if (selected == i)
            {
                active = index;
            }
            next.push_back(std::move(page_.items[i]));
            next.back().parent = newParent;
            self(self, i, index);
        }
    };
    append(append, -1, -1);
    page_.items = std::move(next);
    page_.selected = active;
    Update();
}

void WSDesigner::EraseTrack(int index)
{
    int parent = page_.items[index].parent;
    auto& props = parent < 0 ? page_.canvas : page_.items[parent].props;
    if (!props.count(L"tracks"))
    {
        return;
    }
    auto sizes = Split(props.at(L"tracks"), L'|');
    auto& list = children_[parent + 1];
    auto i = std::find(list.begin(), list.end(), index) - list.begin();
    if (i < int(sizes.size()))
    {
        sizes.erase(sizes.begin() + i);
        props[L"tracks"] = Join(sizes, L'|');
    }
}

void WSDesigner::MoveItem(int delta)
{
    if (mode_ || !Current())
    {
        return;
    }
    auto tree = children_;
    auto parent = Current()->parent;
    auto& list = tree[parent + 1];
    auto pos = int(std::find(list.begin(), list.end(), Active()) - list.begin());
    if (pos + delta < 0 || pos + delta >= int(list.size()))
    {
        return Status(L"已经位于当前布局的边界。");
    }
    Save();
    std::swap(list[pos], list[pos + delta]);
    auto& props = parent < 0 ? page_.canvas : page_.items[parent].props;
    if (props.count(L"tracks"))
    {
        auto sizes = Split(props.at(L"tracks"), L'|');
        sizes.resize(std::max(sizes.size(), list.size()), L"*");
        std::swap(sizes[pos], sizes[pos + delta]);
        props[L"tracks"] = Join(sizes, L'|');
    }
    Reindex(tree, Active());
    Status(L"已调整控件顺序。");
}

void WSDesigner::SnapshotPositions(int parent)
{
    auto origin = parent < 0 ? area_ : rectangles_[parent];
    for (int i : children_[parent + 1])
    {
        auto r = rectangles_[i];
        if (r.w > 0 && r.h > 0)
        {
            r.x = std::clamp(r.x - origin.x, 0, 32767);
            r.y = std::clamp(r.y - origin.y, 0, 32767);
            page_.items[i].rect = r;
        }
    }
}

// 选择多个同级对象时包成一个布局，单选现有布局时直接更换排列方向。
void WSDesigner::ApplyLayout(const std::wstring& mode)
{
    if (mode_ != 0)
    {
        return Status(L"请在设计模式下修改布局。");
    }
    if (!Current() || pageSelected_)
    {
        Save();
        page_.canvas[L"layout"] = mode;
        page_.canvas.emplace(L"gap", L"8");
        page_.canvas.emplace(L"inset", L"12");
        if (!page_.window)
        {
            auto size = PageValue(L"windowwidth") + L"," + PageValue(L"windowheight");
            page_.window = Props{{L"size", size}};
        }
        viewX_ = viewY_ = 0;
        rootLayout_->Configure(page_.canvas);
        SelectPage();
        return;
    }
    if (selection_.size() <= 1 && Current()->tag == L"WSCanvasEditor")
    {
        Apply(L"layout", mode);
        return;
    }
    const int parent = Current()->parent;
    if (selection_.size() < 2 && parent == -1 && children_.front().size() == 1)
    {
        SelectPage();
        ApplyLayout(mode);
        return;
    }
    if (selection_.size() < 2)
    {
        return Status(L"按住 Ctrl 点选同级控件或在空白处框选。要排列全部控件，请先点“整页”。");
    }
    if (page_.items.size() >= 2048 ||
        (parent >= 0 && !IsLayout(page_.items[parent].tag) && page_.items[parent].tag != L"WSCanvasEditor"))
    {
        return Status(L"请在画布或布局容器中选择同级控件。");
    }
    auto tree = children_;
    auto& list = tree[parent + 1];
    std::vector<int> chosen;
    auto origin = parent < 0 ? area_ : rectangles_[parent];
    int left = origin.Right(), top = origin.Bottom(), right = origin.x, bottom = origin.y;
    for (int index : list)
    {
        if (!selection_.count(index))
        {
            continue;
        }
        auto r = rectangles_[index];
        if (r.w <= 0 || r.h <= 0)
        {
            return Status(L"所选对象尚未显示，请先展开相应容器。");
        }
        left = std::min(left, r.x);
        top = std::min(top, r.y);
        right = std::max(right, r.Right());
        bottom = std::max(bottom, r.Bottom());
        chosen.push_back(index);
    }
    if (chosen.size() < 2 || chosen.size() != selection_.size())
    {
        return Status(L"只能组合处于同一层的控件。");
    }
    int depth = 0;
    for (int a = parent; a >= 0; a = page_.items[a].parent)
    {
        ++depth;
    }
    auto below = [&](auto&& self, int node) -> int
    {
        int count = 0;
        for (auto child : tree[node + 1])
        {
            count = std::max(count, self(self, child) + 1);
        }
        return count;
    };
    for (int index : chosen)
    {
        if (depth + 1 + below(below, index) >= 45)
        {
            return Status(L"容器层级过深。");
        }
    }
    Save();
    const int group = int(page_.items.size());
    auto first = chosen.front();
    auto& props = parent < 0 ? page_.canvas : page_.items[parent].props;
    if (props.count(L"tracks"))
    {
        for (auto it = chosen.rbegin(); it != chosen.rend() && *it != first; ++it)
        {
            EraseTrack(*it);
        }
    }
    std::stable_sort(chosen.begin(), chosen.end(),
                     [&](int a, int b)
                     {
                         auto l = rectangles_[a], r = rectangles_[b];
                         if (mode == L"horizontal")
                         {
                             return l.x < r.x;
                         }
                         return l.y == r.y ? l.x < r.x : l.y < r.y;
                     });
    int width = right - left + 16, height = bottom - top + 16;
    if (mode == L"vertical")
    {
        height = std::max(height, int(chosen.size()) * 42 + 8);
    }
    else if (mode == L"grid")
    {
        height = std::max(height, int((chosen.size() + 1) / 2) * 48 + 8);
    }
    int scrollX = parent < 0 ? viewX_ : 0, scrollY = parent < 0 ? viewY_ : 0;
    NimRect box{std::max(0, left - origin.x + scrollX - 8), std::max(0, top - origin.y + scrollY - 8),
                std::clamp(width, 32, 32767), std::clamp(height, 32, 32767)};
    Item layout{L"WSCanvasEditor",
                box,
                {{L"name", NextName(page_)}, {L"layout", mode}, {L"gap", L"8"}, {L"inset", L"8"}},
                parent};
    for (int index : chosen)
    {
        auto& r = page_.items[index].rect;
        r.x = rectangles_[index].x - left + 8;
        r.y = rectangles_[index].y - top + 8;
    }
    page_.items.push_back(std::move(layout));
    list.erase(std::remove_if(list.begin(), list.end(),
                              [&](int index)
                              {
                                  return index != first && selection_.count(index);
                              }),
               list.end());
    *std::find(list.begin(), list.end(), first) = group;
    tree.push_back(chosen);
    Reindex(tree, group);
    Status(L"已创建布局。右侧可调整间距、内边距和尺寸。");
}

// 解除整页布局保留当前画面，解除分组时仅移除容器，子控件回到外层。
void WSDesigner::BreakLayout()
{
    if (mode_ != 0)
    {
        return;
    }
    int group = Active();
    if (Current() && Current()->tag != L"WSCanvasEditor")
    {
        group = Current()->parent;
    }
    if (group < 0)
    {
        if (!Automatic(page_.canvas))
        {
            return Status(L"当前画布已经是自由定位。");
        }
        Save();
        SnapshotPositions(-1);
        page_.canvas.erase(L"layout");
        page_.canvas.erase(L"tracks");
        rootLayout_->Configure(page_.canvas);
        SelectPage();
        return Status(L"整页已改为自由定位，保留当前控件位置。");
    }
    if (page_.items[group].tag != L"WSCanvasEditor" || !Automatic(page_.items[group].props))
    {
        return Status(L"请先选择一个自动布局容器。");
    }
    Save();
    const int parent = page_.items[group].parent;
    auto tree = children_;
    auto& list = tree[parent + 1];
    auto& nested = tree[group + 1];
    SnapshotPositions(group);
    auto box = page_.items[group].rect;
    for (auto i : nested)
    {
        auto& r = page_.items[i].rect;
        r.x = std::clamp(box.x + r.x, 0, 32767);
        r.y = std::clamp(box.y + r.y, 0, 32767);
    }
    auto slot = std::find(list.begin(), list.end(), group);
    auto& props = parent < 0 ? page_.canvas : page_.items[parent].props;
    if (props.count(L"tracks"))
    {
        auto sizes = Split(props.at(L"tracks"), L'|');
        sizes.resize(list.size(), L"*");
        auto it = sizes.erase(sizes.begin() + (slot - list.begin()));
        sizes.insert(it, nested.size(), L"*");
        props[L"tracks"] = Join(sizes, L'|');
    }
    list.insert(list.erase(slot), nested.begin(), nested.end());
    Reindex(tree, nested.empty() ? parent : nested.front());
    Status(L"已解除布局，子控件已保留。");
}

void WSDesigner::ToggleSelection(int index)
{
    if (index < 0)
    {
        return;
    }
    if (Current() && page_.items[index].parent != Current()->parent)
    {
        return Status(L"请选择同一父容器下的对象。");
    }
    auto next = selection_;
    if (next.empty() && Current())
    {
        next.insert(Active());
    }
    if (next.erase(index) == 0)
    {
        next.insert(index);
    }
    Select(next.empty() ? -1 : next.count(index) ? index : *next.begin());
    selection_ = std::move(next);
    Status(L"已选中 " + std::to_wstring(selection_.size()) + L" 个对象。点击横向、纵向或网格进行组合。");
}

bool WSDesigner::LayoutInput(const WSInput& e)
{
    using T = WSInput::Type;
    if (e.type == T::Press && !boxing_)
    {
        auto hit = Hit(e.x, e.y);
        if (e.ctrl)
        {
            ToggleSelection(hit);
            return true;
        }
        if (hit < 0)
        {
            Select(-1);
            boxing_ = true;
            x_ = e.x;
            y_ = e.y;
            marquee_ = {x_, y_, 0, 0};
            return true;
        }
        selection_.clear();
    }
    if (e.key == WSInput::Key::SelectAll)
    {
        auto& group = children_[Current() ? Current()->parent + 1 : 0];
        if (!group.empty())
        {
            Select(group.front());
            selection_.insert(group.begin(), group.end());
        }
        return true;
    }
    if (!boxing_)
    {
        return false;
    }
    if (e.type == T::Cancel || e.type == T::Blur || e.key == WSInput::Key::Escape)
    {
        boxing_ = false;
        return true;
    }
    if (e.type == T::Move || e.type == T::Release)
    {
        marquee_ = {std::min(x_, e.x), std::min(y_, e.y), std::abs(x_ - e.x), std::abs(y_ - e.y)};
        if (e.type == T::Release)
        {
            boxing_ = false;
            std::set<int> next;
            for (int i : children_[0])
            {
                auto r = rectangles_[i];
                if (marquee_.w > 3 && marquee_.h > 3 && r.x < marquee_.Right() && r.Right() > marquee_.x &&
                    r.y < marquee_.Bottom() && r.Bottom() > marquee_.y)
                {
                    next.insert(i);
                }
            }
            if (next.empty())
            {
                SelectPage();
            }
            else
            {
                Select(*next.begin());
                selection_ = std::move(next);
                Status(L"已框选 " + std::to_wstring(selection_.size()) + L" 个对象。");
            }
        }
    }
    return true;
}

void WSDesigner::DrawSelection(NimCanvas& p)
{
    if (mode_ != 0)
    {
        return;
    }
    auto theme = WSThemeManager::Current();
    for (int index : selection_)
    {
        if (index >= 0 && index < int(rectangles_.size()) && rectangles_[index].w > 0)
        {
            p.Stroke(rectangles_[index].Inset(-2, -2), theme.accent);
        }
    }
    if (boxing_)
    {
        p.Fill(marquee_, (theme.accent & 0xffffffu) | 0x24000000u);
        p.Stroke(marquee_, theme.accent);
    }
}

// 子项可以单独调整布局尺寸，不必手工改写整组的权重列表。
bool WSDesigner::UsesTracks(int index) const
{
    if (index < 0 || index >= int(page_.items.size()))
    {
        return false;
    }
    const auto parent = page_.items[index].parent;
    if (parent >= 0 && page_.items[parent].tag != L"WSCanvasEditor")
    {
        return false;
    }
    const auto& props = parent < 0 ? page_.canvas : page_.items[parent].props;
    return Automatic(props) && props.at(L"layout") != L"grid";
}

std::wstring WSDesigner::TrackValue(int index) const
{
    const int parent = page_.items[index].parent;
    auto& props = parent < 0 ? page_.canvas : page_.items[parent].props;
    auto& list = children_[parent + 1];
    size_t pos = std::find(list.begin(), list.end(), index) - list.begin();
    auto tracks = Split(props.count(L"tracks") ? props.at(L"tracks") : L"", L'|');
    return pos < tracks.size() ? tracks[pos] : L"*";
}

bool WSDesigner::SetTrack(int index, const std::wstring& value)
{
    if (!ValidTracks(value) || value.find(L'|') != std::wstring::npos)
    {
        Status(L"请输入固定尺寸或伸缩权重，例如 80、*、2*。");
        return false;
    }
    const auto next = value.empty() ? L"*" : value;
    if (TrackValue(index) == next)
    {
        return true;
    }
    Save();
    int parent = page_.items[index].parent;
    auto& props = parent < 0 ? page_.canvas : page_.items[parent].props;
    auto& list = children_[parent + 1];
    auto pos = std::find(list.begin(), list.end(), index) - list.begin();
    auto tracks = Split(props[L"tracks"], L'|');
    tracks.resize(std::max(tracks.size(), list.size()), L"*");
    tracks[pos] = next;
    props[L"tracks"] = Join(tracks, L'|');
    Update(true);
    return true;
}

void WSDesigner::MoveTo(int parent)
{
    int index = Active();
    int oldParent = page_.items[index].parent;
    int depth = 0;
    for (int i = parent; i >= 0; i = page_.items[i].parent)
    {
        if (i == index)
        {
            return;
        }
        ++depth;
    }
    auto tree = children_;
    auto depthBelow = [&](auto&& self, int node) -> int
    {
        int n = 0;
        for (auto child : tree[node + 1])
        {
            n = std::max(n, self(self, child) + 1);
        }
        return n;
    };
    if (depth + depthBelow(depthBelow, index) >= 45)
    {
        Status(L"容器层级过深。");
        grab_ = -1;
        dragging_ = false;
        return;
    }
    if (!dragging_)
    {
        Save();
    }
    auto& item = page_.items[index];
    auto rect = Managed(index) ? drop_ : rectangles_[index];
    if (dragging_)
    {
        auto origin = oldParent < 0 ? area_ : rectangles_[oldParent];
        rect.x = item.rect.x + origin.x - (oldParent < 0 ? viewX_ : 0);
        rect.y = item.rect.y + origin.y - (oldParent < 0 ? viewY_ : 0);
    }
    auto target = parent < 0 ? area_ : rectangles_[parent];
    item.rect.x = std::clamp(rect.x - target.x + (parent < 0 ? viewX_ : 0), 0, 32767);
    item.rect.y = std::clamp(rect.y - target.y + (parent < 0 ? viewY_ : 0), 0, 32767);
    EraseTrack(index);
    auto& previous = tree[oldParent + 1];
    previous.erase(std::find(previous.begin(), previous.end(), index));
    tree[parent + 1].push_back(index);
    Reindex(tree, index);
    Status(parent < 0 ? L"已移到外层画布。" : L"已移入目标容器。");
}
