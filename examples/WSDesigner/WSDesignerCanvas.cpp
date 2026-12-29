#include "WSDesigner.h"
#include <cwctype>

void WSDesigner::BindPalette()
{
    auto palette = Get<WSRenderView>(L"palette");
    palette->render = [this](NimCanvas& p, NimRect r)
    {
        DrawPalette(p, r);
    };
    palette->input = [this](const WSInput& e)
    {
        return PaletteInput(e);
    };
    Get(L"query")->changed = [this](const WSChange& e)
    {
        FilterPalette(e.value);
    };
    FilterPalette(L"");
}

void WSDesigner::FilterPalette(const std::wstring& query)
{
    CancelDrop();
    palette_.clear();
    std::vector<std::wstring> types{L"horizontal", L"vertical", L"grid", L"flow", L"form", L"stack", L"anchor"};
    const auto& tags = WSWidget::Tags();
    types.insert(types.end(), tags.begin(), tags.end());
    for (const auto& tag : types)
    {
        const auto& spec = Definition(tag);
        auto title = spec.label + L" " + tag + L" " + spec.category + L" " + spec.keywords;
        if (!WSRegistry::Source(tag).empty())
        {
            title += L" 第三方控件";
        }
        if (query.empty() || std::search(title.begin(), title.end(), query.begin(), query.end(),
                                         [](wchar_t a, wchar_t b)
                                         {
                                             return std::towlower(a) == std::towlower(b);
                                         }) != title.end())
        {
            palette_.push_back(tag);
        }
    }
    // 完整类名优先，搜索 WSForm 时不应先选到 WSFormItem。
    auto exact =
        std::find_if(palette_.begin(), palette_.end(),
                     [&](const std::wstring& tag)
                     {
                         const auto& label = Definition(tag).label;
                         return label == query || (tag.size() == query.size() &&
                                                   std::equal(tag.begin(), tag.end(), query.begin(),
                                                              [](wchar_t a, wchar_t b)
                                                              {
                                                                  return std::towlower(a) == std::towlower(b);
                                                              }));
                     });
    if (exact != palette_.end())
    {
        std::rotate(palette_.begin(), exact, std::next(exact));
    }
    paletteHot_ = paletteIndex_ = -1;
    paletteFirst_ = 0;
    Get(L"palette")->Refresh();
}

void WSDesigner::DrawPalette(NimCanvas& p, NimRect r)
{
    auto t = WSThemeManager::Current();
    p.Fill(r, t.surface);
    int count = int(palette_.size());
    if (!count)
    {
        p.Text(r, L"没有匹配的控件", t.muted, 13, 1);
        return;
    }
    int visible = std::max(1, r.h / 44);
    paletteFirst_ = std::clamp(paletteFirst_, 0, std::max(0, count - visible));
    for (int i = paletteFirst_; i < count && i <= paletteFirst_ + visible; ++i)
    {
        int y = r.y + (i - paletteFirst_) * 44;
        bool picked = i == paletteIndex_;
        auto& tag = palette_[i];
        if (picked || i == paletteHot_)
        {
            WSPainter::RoundRect(p, {r.x, y + 1, r.w - 6, 42}, 6, picked ? t.tint : t.panel);
        }
        auto icon = WSLayout::Automatic(tag)                  ? L"layout"
                    : IsTable(tag)                            ? L"grid"
                    : IsContainer(tag)                        ? L"layout"
                    : tag == L"WSChart"                       ? L"bar-chart-2"
                    : tag.find(L"Edit") != std::wstring::npos ? L"edit-3"
                                                              : L"box";
        WSPainter::Icon(p, {r.x + 7, y + 13, 18, 18}, icon, t.accent);
        p.Text({r.x + 35, y + 2, r.w - 45, 22}, Definition(tag).label, t.ink, 13, 0, true);
        auto caption =
            WSRegistry::Source(tag).empty() ? tag : L"扩展 · " + Definition(tag).category + L" / " + tag;
        p.Text({r.x + 35, y + 22, r.w - 45, 18}, caption, t.muted, 11);
    }
    if (count > visible)
    {
        int h = std::max(14, r.h * visible / count);
        p.Fill({r.Right() - 4, r.y + (r.h - h) * paletteFirst_ / (count - visible), 3, h}, t.line);
    }
}

void WSDesigner::CancelDrop()
{
    pendingType_.clear();
    dropping_ = false;
    Get(L"design")->Refresh();
}

int WSDesigner::DropParent(int x, int y) const
{
    for (auto i = order_.rbegin(); i != order_.rend(); ++i)
    {
        if (IsContainer(page_.items[*i].tag) && rectangles_[*i].Has(x, y))
        {
            return *i;
        }
    }
    return -1;
}

// 按下仅选中候选项。跨过拖动阈值并在画布内松开，才创建对象并写入撤销记录。
bool WSDesigner::PaletteInput(const WSInput& e)
{
    using T = WSInput::Type;
    auto r = Get(L"palette")->Bounds();
    const int index = r.Has(e.x, e.y) ? paletteFirst_ + (e.y - r.y) / 44 : -1;
    if (e.type == T::Wheel)
    {
        paletteFirst_ = std::clamp(paletteFirst_ + 3 * e.delta, 0,
                                   std::max(0, int(palette_.size()) - std::max(1, r.h / 44)));
        return true;
    }
    if (e.type == T::Cancel || e.type == T::Blur || e.key == WSInput::Key::Escape)
    {
        CancelDrop();
        return true;
    }
    if (e.type == T::Leave)
    {
        paletteHot_ = -1;
        return true;
    }
    if (e.Click())
    {
        CancelDrop();
        if (mode_ != 0)
        {
            Status(L"请切回设计模式再拖入控件。");
            return true;
        }
        if (index >= 0 && index < int(palette_.size()))
        {
            paletteIndex_ = index;
            pendingType_ = palette_[index];
            x_ = e.x;
            y_ = e.y;
            Status(Definition(pendingType_).label + L"    按住左键拖到画布，松开后添加。");
        }
        return true;
    }
    if (e.type == T::Move)
    {
        paletteHot_ = index;
    }
    if (pendingType_.empty() || (e.type != T::Move && e.type != T::Release))
    {
        return true;
    }
    const bool moved = std::abs(e.x - x_) + std::abs(e.y - y_) > 5;
    dropping_ = moved && area_.Has(e.x, e.y) && mode_ == 0;
    int parent = DropParent(e.x, e.y);
    if (dropping_)
    {
        const auto& spec = Definition(pendingType_);
        auto box = parent >= 0 ? rectangles_[parent] : area_;
        int width = std::min(spec.width, box.w), height = std::min(spec.height, box.h);
        const auto snap = [](int v)
        {
            return (v + 4) / 8 * 8;
        };
        drop_ = {box.x + std::clamp(snap(e.x - box.x - 12), 0, box.w - width),
                 box.y + std::clamp(snap(e.y - box.y - 12), 0, box.h - height), width, height};
    }
    Get(L"design")->InvalidatePaint(area_);
    if (e.type == T::Release)
    {
        if (dropping_)
        {
            auto box = parent >= 0 ? rectangles_[parent] : area_;
            auto target = drop_;
            target.x += (parent < 0 ? viewX_ : 0) - box.x;
            target.y += (parent < 0 ? viewY_ : 0) - box.y;
            Add(pendingType_, target, parent);
        }
        CancelDrop();
    }
    return true;
}

void WSDesigner::BindCanvas()
{
    auto view = Get<WSRenderView>(L"design");
    view->render = [this](NimCanvas& p, NimRect r)
    {
        Paint(p, r);
    };
    view->input = [this](const WSInput& e)
    {
        return Input(e);
    };
    view->acceptsText = [this]
    {
        return bool(inline_.control) || (mode_ == 1 && Current() && preview_[Active()]->AcceptsText());
    };
    view->acceptsPaste = [this]
    {
        return bool(inline_.control) || (mode_ == 1 && Current() && preview_[Active()]->CanPaste());
    };
    view->needsFrame = [this]
    {
        return mode_ == 1 && std::any_of(preview_.begin(), preview_.end(),
                                         [](const auto& item)
                                         {
                                             return item->Animated();
                                         });
    };
    view->advance = [this](WSWidget::WSClock::time_point now)
    {
        bool redraw = false;
        const auto controls = preview_;
        for (auto& item : controls)
        {
            if (mode_ == 1 && item->Animated())
            {
                redraw |= item->Tick(now);
            }
        }
        return redraw;
    };
}

// 普通容器根据自己的 Slot 排列子控件，绝对画布保留设计时的逻辑坐标。
NimRect WSDesigner::ChildRect(int index, int slot) const
{
    const auto& parent = page_.items[index];
    auto r = rectangles_[index];
    const auto& list = children_[index + 1];
    const auto& child = page_.items[list[slot]];
    if (parent.tag == L"WSCanvasEditor" && !Automatic(parent.props))
    {
        auto rect = child.rect;
        rect.x += r.x;
        rect.y += r.y;
        return rect;
    }
    if (!IsLayout(parent.tag))
    {
        return preview_[index]->Slot(slot);
    }
    auto padding = Split(Value(parent, L"padding"), L',');
    if (padding.size() == 4)
    {
        int x = std::clamp(Integer(padding[0], 0), 0, 32767);
        int y = std::clamp(Integer(padding[1], 0), 0, 32767);
        r.x += x;
        r.y += y;
        r.w -= x + std::clamp(Integer(padding[2], 0), 0, 32767);
        r.h -= y + std::clamp(Integer(padding[3], 0), 0, 32767);
    }
    if (parent.tag == L"Box" || parent.tag == L"TabBox")
    {
        return slot && parent.tag == L"TabBox" ? NimRect{} : r;
    }
    const bool horizontal = parent.tag == L"HBox";
    int gap = std::clamp(Integer(Value(parent, L"childmargin"), 0), 0, 4096);
    int space = (horizontal ? r.w : r.h) - (int(list.size()) - 1) * gap;
    int flex = 0;
    auto extent = [&](int i)
    {
        const auto& props = page_.items[i].props;
        auto it = props.find(horizontal ? L"width" : L"height");
        return it == props.end() ? -1 : std::clamp(Integer(it->second, -1), -1, 32767);
    };
    for (int i : list)
    {
        auto size = extent(i);
        if (size >= 0)
        {
            space -= size;
        }
        else
        {
            ++flex;
        }
    }
    int offset = 0;
    for (int i = 0; i <= slot; ++i)
    {
        auto size = extent(list[i]);
        if (size < 0)
        {
            size = std::max(0, space / flex);
            space -= size;
            --flex;
        }
        if (i == slot)
        {
            return horizontal ? NimRect{r.x + offset, r.y, size, r.h} : NimRect{r.x, r.y + offset, r.w, size};
        }
        offset += size + gap;
    }
    return {};
}

void WSDesigner::PaintItem(NimCanvas& p, int index, NimRect rect)
{
    const auto& item = page_.items[index];
    if (rect.w <= 0 || rect.h <= 0 || (mode_ == 1 && Value(item, L"visible") == L"false"))
    {
        return;
    }
    auto canvas = Get(L"design");
    auto w = preview_[index];
    const auto& list = children_[index + 1];
    rectangles_[index] = rect;
    order_.push_back(index);
    w->window = canvas->window;
    w->scale = canvas->scale;
    w->copy = canvas->copy;
    w->invalidate = canvas->invalidate;
    w->arrange = canvas->arrange;
    w->measure = canvas->measure;
    w->repaint = canvas->repaint;
    if (auto layout = std::dynamic_pointer_cast<WSCanvasEditor>(w))
    {
        PrepareLayout(*layout, rect, list);
    }
    w->Arrange(rect, list.size());
    p.Save(rect);
    if (item.missing || (!WSRegistry::Source(item.tag).empty() && w->tag != item.tag))
    {
        p.Fill(rect, w->theme.panel);
        p.Stroke(rect, w->theme.warning);
        p.Text(rect.Inset(6, 0), L"控件不可用 · " + item.tag, w->theme.warning, w->theme.font, 1);
    }
    else if (IsLayout(item.tag) || item.tag == L"Label" || item.tag == L"Control")
    {
        p.Fill(rect, w->theme.surface);
        p.Text(rect.Inset(6, 0), w->text, w->theme.ink, w->theme.font);
    }
    else
    {
        w->Paint(p, mode_ == 1 && index == over_, mode_ == 1 && index == Active(), true);
    }
    if (mode_ == 0 && IsContainer(item.tag))
    {
        p.Stroke(rect, w->theme.line);
        if (list.empty() && rect.h >= 80)
        {
            p.Text({rect.x, rect.Bottom() - 34, rect.w, 28}, L"拖入子控件", w->theme.muted, 12, 1);
        }
    }
    for (int i = 0; i < int(list.size()); ++i)
    {
        PaintItem(p, list[i], ChildRect(index, i));
    }
    p.Restore();
}

void WSDesigner::Paint(NimCanvas& p, NimRect area)
{
    area_ = area;
    auto theme = WSThemeManager::Current();
    p.Fill(area, theme.surface);
    if (!mode_)
    {
        for (int y = 0; y < area.h; y += 16)
        {
            for (int x = 0; x < area.w; x += 16)
            {
                p.Fill({area.x + x, area.y + y, 2, 2}, theme.line);
            }
        }
        if (page_.items.empty())
        {
            int y = area.y + area.h / 2;
            WSPainter::Icon(p, {area.x + area.w / 2 - 19, y - 62, 38, 38}, L"layers", theme.accent);
            p.Text({area.x, y - 10, area.w, 30}, L"拖一个控件到这里", theme.ink, 19, 1, true);
            p.Text({area.x, y + 24, area.w, 26}, L"或从工具栏打开布局文件、导入 XML", theme.muted, 13, 1);
        }
    }
    order_.clear();
    std::fill(rectangles_.begin(), rectangles_.end(), NimRect{});
    PrepareLayout(*rootLayout_, area, children_.front());
    rootLayout_->Arrange(area, children_.front().size());
    size_t rootSlot = 0;
    for (auto index : children_.front())
    {
        auto r = page_.items[index].rect;
        r.x += area.x - viewX_;
        r.y += area.y - viewY_;
        if (Automatic(page_.canvas))
        {
            r = rootLayout_->Slot(rootSlot);
        }
        ++rootSlot;
        PaintItem(p, index, r);
    }
    DrawSelection(p);
    if (mode_ == 0 && destination_ >= -1)
    {
        auto box = destination_ < 0 ? area_ : rectangles_[destination_];
        if (Current() && Managed(Active()))
        {
            p.Stroke(drop_, theme.accent);
        }
        p.Fill(box, (theme.accent & 0xffffffu) | 0x16000000u);
        p.Stroke(box.Inset(1, 1), theme.accent);
    }
    if (!mode_ && Current() && rectangles_[Active()].w > 0)
    {
        const auto rect = rectangles_[Active()];
        p.Stroke(rect.Inset(-2, -2), theme.accent);
        if (!Managed(Active()))
        {
            p.Fill({rect.Right() - 5, rect.Bottom() - 5, 10, 10}, theme.accent);
        }
    }
    if (dropping_)
    {
        p.Fill(drop_, (theme.accent & 0xffffffu) | 0x33000000u);
        p.Stroke(drop_, theme.accent);
        p.Text(drop_, Definition(pendingType_).label, theme.accent, 13, 1, true);
    }
    if (inline_.control)
    {
        inline_.control->Paint(p, true, true, true);
    }
}

int WSDesigner::Hit(int x, int y) const
{
    for (auto it = order_.rbegin(); it != order_.rend(); ++it)
    {
        if (rectangles_[*it].Inset(mode_ == 0 ? -3 : 0, mode_ == 0 ? -3 : 0).Has(x, y))
        {
            int parent = page_.items[*it].parent;
            while (parent >= 0 && rectangles_[parent].Has(x, y))
            {
                parent = page_.items[parent].parent;
            }
            if (parent < 0)
            {
                return *it;
            }
        }
    }
    return -1;
}

bool WSDesigner::PreviewInput(const WSInput& e)
{
    using T = WSInput::Type;
    int target = Hit(e.x, e.y);
    if (e.type == T::Leave || e.type == T::Move)
    {
        if (e.type == T::Leave)
        {
            target = -1;
        }
        if (over_ >= 0 && over_ != target && over_ < int(preview_.size()))
        {
            preview_[over_]->Input({T::Leave});
        }
        over_ = target;
    }
    if (e.Click() || e.type == T::Context || e.type == T::Drop)
    {
        if (Current() && Active() != target)
        {
            preview_[Active()]->Input({T::Blur});
        }
        Select(target);
        grab_ = e.Click() ? target : -1;
    }
    if (e.type == T::Key || e.type == T::Blur || e.type == T::Cancel)
    {
        target = Active();
    }
    else if (grab_ >= 0 && (e.type == T::Move || e.type == T::Release))
    {
        target = grab_;
    }
    if (e.type == T::Release || e.type == T::Cancel || e.type == T::Blur)
    {
        grab_ = -1;
    }
    if (target >= 0 && target < int(preview_.size()))
    {
        auto w = preview_[target];
        if (w->tag == L"WSFileExplorer" && e.Click())
        {
            auto files = std::static_pointer_cast<WSFileExplorer>(w);
            if (files->Directory().empty())
            {
                files->Open(files->Get(L"path", L"."));
                return true;
            }
        }
        w->Input(e);
    }
    return true;
}

bool WSDesigner::Input(const WSInput& e)
{
    using T = WSInput::Type;
    using K = WSInput::Key;
    if (mode_ == 1)
    {
        return PreviewInput(e);
    }
    if (e.type == T::Drop && mode_ == 0)
    {
        auto path = e.text.substr(0, e.text.find_first_of(L"\r\n"));
        if (!path.empty())
        {
            Get(L"open")->Input(e);
        }
        return true;
    }
    if (mode_ == 2 || InlineInput(e))
    {
        return true;
    }
    if (LayoutInput(e))
    {
        return true;
    }
    if (e.type == T::Wheel)
    {
        if (Automatic(page_.canvas))
        {
            return true;
        }
        int right = area_.w, bottom = area_.h;
        for (auto i : children_.front())
        {
            right = std::max(right, page_.items[i].rect.Right() + 16);
            bottom = std::max(bottom, page_.items[i].rect.Bottom() + 16);
        }
        if (e.shift)
        {
            viewX_ = std::clamp(viewX_ + e.delta * 48, 0, right - area_.w);
        }
        else
        {
            viewY_ = std::clamp(viewY_ + e.delta * 48, 0, bottom - area_.h);
        }
        return true;
    }
    if (e.key == K::Undo || e.key == K::Redo)
    {
        Step(e.key == K::Redo);
        return true;
    }
    if (e.key == K::Delete)
    {
        Remove();
        return true;
    }
    if (e.Click())
    {
        destination_ = -2;
        int index = Hit(e.x, e.y);
        if (index != Active())
        {
            Select(index);
        }
        grab_ = -1;
        dragging_ = false;
        if (!Current())
        {
            return true;
        }
        auto r = rectangles_[index];
        if (IsTable(Current()->tag))
        {
            CellAt(*Current(), r, e.x, e.y);
        }
        if (e.type == T::Double)
        {
            BeginInline(r);
            return true;
        }
        grab_ = index;
        original_ = Current()->rect;
        resize_ = e.x >= r.Right() - 10 && e.y >= r.Bottom() - 10;
        x_ = e.x;
        y_ = e.y;
        return true;
    }
    if (grab_ >= 0 && grab_ == Active() && e.type == T::Move)
    {
        auto& item = page_.items[grab_];
        if (std::abs(e.x - x_) + std::abs(e.y - y_) >= 4 && !resize_)
        {
            // 只在目标容器改变时重新挂接，不允许拖到自己的后代中。
            destination_ = -2;
            const auto target = DropParent(e.x, e.y);
            bool own = false;
            for (int ancestor = target; ancestor >= 0; ancestor = page_.items[ancestor].parent)
            {
                if (ancestor == grab_)
                {
                    own = true;
                    break;
                }
            }
            if (!own && area_.Has(e.x, e.y) && target != item.parent)
            {
                destination_ = target;
            }
        }
        const bool fixed = Managed(grab_);
        if (fixed)
        {
            drop_ = rectangles_[grab_];
            drop_.x += e.x - x_;
            drop_.y += e.y - y_;
            return true;
        }
        if (!dragging_)
        {
            if (std::abs(e.x - x_) + std::abs(e.y - y_) < 3)
            {
                return true;
            }
            Save();
            dragging_ = true;
        }
        auto snap = [&](int value)
        {
            return e.shift ? value : int(std::round(value / 8.)) * 8;
        };
        auto& r = item.rect;
        if (resize_)
        {
            r.w = std::clamp(snap(original_.w + e.x - x_), 24, 32767);
            r.h = std::clamp(snap(original_.h + e.y - y_), 20, 32767);
        }
        else
        {
            r.x = std::clamp(snap(original_.x + e.x - x_), 0, 32767);
            r.y = std::clamp(snap(original_.y + e.y - y_), 0, 32767);
        }
    }
    if (e.type == T::Release || e.type == T::Cancel || e.type == T::Blur || e.key == K::Escape)
    {
        if (e.type == T::Release && !area_.Has(e.x, e.y))
        {
            destination_ = -2;
        }
        if (e.type == T::Release && destination_ >= -1 && grab_ == Active() && Current())
        {
            MoveTo(destination_);
            destination_ = -2;
            return true;
        }
        destination_ = -2;
        if (dragging_)
        {
            if ((e.type == T::Cancel || e.key == K::Escape) && !undo_.empty())
            {
                page_ = std::move(undo_.back());
                undo_.pop_back();
            }
            Describe(true);
        }
        dragging_ = false;
        grab_ = -1;
    }
    return true;
}

// 和窗口宿主使用相同的测量规则。设计状态下仍允许选中隐藏的对象。
void WSDesigner::PrepareLayout(WSCanvasEditor& layout, NimRect rect, const std::vector<int>& list)
{
    std::vector<WSLayoutItem> items;
    std::vector<NimRect> positions;
    for (int i : list)
    {
        auto item = WSLayoutItem::From(*preview_[i], rect);
        item.visible = mode_ == 0 || item.visible;
        items.push_back(std::move(item));
        positions.push_back(page_.items[i].rect);
    }
    layout.SetLayoutItems(std::move(items));
    layout.SetPositions(std::move(positions));
}
