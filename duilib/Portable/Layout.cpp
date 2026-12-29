#include "Document.h"
#include "duilib/Widgets/WSCanvasEditor.h"

bool NimNode::Interactive() const
{
    return enabled && (widget || Editable() || tag == "Button" || tag == "WSCheck" || tag == "WSRadio" ||
                       tag == "WSSelect" || grid);
}

NimNode* NimNode::Hit(int x, int y)
{
    if (!visible || !rect.Has(x, y))
    {
        return nullptr;
    }
    for (int i = int(children.size()) - 1; i >= 0; --i)
    {
        if (tag == "TabBox" && tab != i)
        {
            continue;
        }
        if (auto* child = children[i]->Hit(x, y))
        {
            return child;
        }
    }
    return this;
}

int NimNode::WrapAt(int available) const
{
    if (wrap <= 0 || wrap >= int(children.size()))
    {
        return 0;
    }
    int used = -gap;
    for (auto& item : children)
    {
        if (item->visible)
        {
            used += std::max(0, item->width) + item->margin.left + item->margin.right + gap;
        }
    }
    return used > available ? wrap : 0;
}

// 先扣掉固定宽高和间距，再分配剩余空间。小窗口中优先满足子控件最小尺寸。
void NimNode::RowLayout(NimRect inner, bool horizontal, int first, int last)
{
    int remaining = (horizontal ? inner.w : inner.h) + gap;
    int flex = 0;
    struct Item
    {
        NimNode* node;
        int size, minimum;
    };
    std::vector<Item> list;
    for (int i = first; i < last; ++i)
    {
        auto& node = *children[i];
        if (!node.visible)
        {
            continue;
        }
        int v = horizontal ? node.width : node.height;
        int minimum = horizontal ? node.minWidth : node.minHeight;
        if (!horizontal && node.WrapAt(inner.w) && v > 0)
        {
            v *= 2;
        }
        if (v < 0)
        {
            ++flex;
        }
        else
        {
            v = std::max(v, minimum);
            remaining -= v;
        }
        remaining -=
            gap + (horizontal ? node.margin.left + node.margin.right : node.margin.top + node.margin.bottom);
        list.push_back({&node, v, minimum});
    }
    // 最小尺寸超过均分值时先给它固定尺寸，再均分其余空间。
    for (bool changed = true; changed && flex;)
    {
        changed = false;
        for (auto& item : list)
        {
            if (item.size < 0 && flex && item.minimum > remaining / flex)
            {
                item.size = item.minimum;
                remaining -= item.size;
                --flex;
                changed = true;
            }
        }
    }
    int start = horizontal ? inner.x : inner.y;
    for (auto& item : list)
    {
        auto& node = *item.node;
        auto m = node.margin;
        int size = item.size;
        if (size < 0)
        {
            size = std::max(0, remaining / flex);
            --flex;
            remaining -= size;
        }
        int w = horizontal ? size : (node.width >= 0 ? node.width : inner.w - m.left - m.right);
        int h = horizontal ? (node.height >= 0 ? node.height : inner.h - m.top - m.bottom) : size;
        w = std::max(node.minWidth, w);
        h = std::max(node.minHeight, h);
        int x = (horizontal ? start : inner.x) + m.left;
        int y = (horizontal ? inner.y : start) + m.top;
        if (horizontal && node.Get("valign") == "center")
        {
            y += (inner.h - h - m.top - m.bottom) / 2;
        }
        node.Arrange({x, y, w, h});
        start += size + gap + (horizontal ? m.left + m.right : m.top + m.bottom);
    }
}

void NimNode::Arrange(NimRect area)
{
    rect = area;
    if (widget)
    {
        auto* ancestor = parent;
        while (ancestor && !ancestor->widget)
        {
            ancestor = ancestor->parent;
        }
        widget->SetEventParent(ancestor ? ancestor->widget : nullptr);
        if (auto layout = std::dynamic_pointer_cast<WSCanvasEditor>(widget))
        {
            std::vector<WSLayoutItem> items;
            items.reserve(children.size());
            for (const auto& child : children)
            {
                WSLayoutItem item;
                if (child->widget)
                {
                    item = WSLayoutItem::From(*child->widget, area);
                }
                else
                {
                    item.minWidth = child->minWidth;
                    item.minHeight = child->minHeight;
                    item.preferred = {0, 0, child->width > 0 ? child->width : 120,
                                      child->height > 0 ? child->height : 36};
                }
                item.visible = item.visible && child->visible;
                items.push_back(std::move(item));
            }
            layout->SetLayoutItems(std::move(items));
        }
        widget->Arrange(area, children.size());
        for (size_t i = 0; i < children.size(); ++i)
        {
            auto slot = widget->Slot(i);
            if (slot.w <= 0 || slot.h <= 0)
            {
                children[i]->rect = {};
            }
            else
            {
                children[i]->Arrange(slot);
            }
        }
        return;
    }
    if (grid)
    {
        grid->Reflow(grid->table, area.w, area.h, 100);
        return;
    }
    if (children.empty())
    {
        return;
    }
    NimRect inner{area.x + padding.left, area.y + padding.top,
                  std::max(0, area.w - padding.left - padding.right),
                  std::max(0, area.h - padding.top - padding.bottom)};
    if (tag == "HBox" || tag == "WSToolbar")
    {
        if (int split = WrapAt(inner.w))
        {
            inner.h /= 2;
            RowLayout(inner, true, 0, split);
            inner.y += inner.h;
            RowLayout(inner, true, split, children.size());
        }
        else
        {
            RowLayout(inner, true, 0, children.size());
        }
    }
    else if (tag == "VBox")
    {
        RowLayout(inner, false, 0, children.size());
    }
    else if (tag == "WSViewport")
    {
        int contentWidth = inner.w, contentHeight = -gap;
        for (auto& c : children)
        {
            if (c->visible)
            {
                contentWidth = std::max({contentWidth, c->width, c->minWidth});
                contentHeight += std::max(c->height < 0 ? inner.h : c->height, c->minHeight) + gap;
            }
        }
        maxX = std::max(0, contentWidth - inner.w);
        maxY = std::max(0, contentHeight - inner.h);
        scrollX = std::clamp(scrollX, 0, maxX);
        scrollY = std::clamp(scrollY, 0, maxY);
        inner.x -= scrollX;
        inner.y -= scrollY;
        inner.w = contentWidth;
        inner.h = std::max(contentHeight, inner.h);
        RowLayout(inner, false, 0, children.size());
    }
    else
    {
        for (auto& c : children)
        {
            if (c->visible)
            {
                c->Arrange(inner);
            }
        }
    }
}
