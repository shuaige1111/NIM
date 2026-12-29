#include "Scene.h"
#include "duilib/Widgets/WSOverlay.h"
#include <cmath>

void NimScene::PaintChart(NimCanvas& painter, NimNode& node)
{
    auto r = node.rect;
    const int size = node.qr.Size();
    if (size)
    {
        int step = std::min(r.w, r.h) / (size + 8);
        if (step < 1)
        {
            return;
        }
        int x0 = r.x + (r.w - size * step) / 2, y0 = r.y + (r.h - size * step) / 2;
        painter.Fill({x0 - 4 * step, y0 - 4 * step, (size + 8) * step, (size + 8) * step}, 0xffffffff);
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                if (node.qr.IsDark(x, y))
                {
                    painter.Fill({x0 + x * step, y0 + y * step, step, step}, 0xff0b1926);
                }
            }
        }
        return;
    }
    if (r.w < 66 || r.h < 66)
    {
        return;
    }
    auto data = WSVisualData::Fit(node.points, std::max(1, node.plot == 1 ? r.h / 24 : r.w / 98), L"其他");
    if (!data.total)
    {
        painter.Text(r, L"暂无可绘制的数据", 0xff9fb3ca, 14, 1);
        return;
    }
    constexpr uint32_t colors[] = {0xff55d7c6, 0xff82b0ff, 0xfffab77c, 0xffaf9aff, 0xffff82a7, 0xff74d295};
    int step = r.w / int(data.points.size()), base = r.Bottom() - 26, radius = std::min(r.h / 2, r.w / 4) - 6;
    double angle = -1.57079632679;
    int last = 0;
    for (size_t i = 0; i < data.points.size(); ++i)
    {
        auto& [name, value] = data.points[i];
        const auto color = colors[i % 6];
        wchar_t label[64]{};
        if (node.plot == 1)
        {
            double portion = std::abs(value) / data.total;
            std::swprintf(label, 64, L"  %.1f%%", portion * 100);
            painter.Arc(r.x + radius + 6, r.y + r.h / 2, radius, angle, portion * 6.28318530718, color);
            angle += portion * 6.28318530718;
            painter.Text({r.x + radius * 2 + 20, r.y + 24 * int(i), r.w - radius * 2 - 21, 24}, name + label,
                         color);
        }
        else
        {
            int x = r.x + int(i) * step + step / 2, y = base - int(std::abs(value) / data.peak * (r.h - 54));
            if (node.plot == 0)
            {
                painter.Fill({x - step / 4, y, step / 2, base - y}, color);
            }
            else
            {
                if (i)
                {
                    painter.Line(x - step, last, x, y, colors[0], 2);
                }
                painter.Arc(x, y, 4, 0, 6.284, color);
                last = y;
            }
            std::swprintf(label, 64, L"%.2f", value);
            painter.Text({x - step / 2, y - 23, step, 21}, label, color, 13, 1);
            painter.Text({x - step / 2, base, step, 23}, name, 0xffd0deea, 13, 1);
        }
    }
}

void NimScene::PaintNode(NimCanvas& painter, NimNode& node)
{
    // 初始隐藏的节点也需要重排回调，应用重新显示它时才能请求下一帧。
    if (node.widget)
    {
        auto& w = *node.widget;
        w.invalidate = [weak = std::weak_ptr<bool>(refresh_)]
        {
            if (auto flag = weak.lock())
            {
                *flag = true;
            }
        };
        w.arrange = w.invalidate;
        w.measure = w.invalidate;
    }
    const auto r = node.rect;
    if (!node.visible || r.w <= 0 || r.h <= 0 || r.Right() < 0 || r.Bottom() < 0 || r.x >= width ||
        r.y >= height)
    {
        return;
    }
    if (r.Right() <= lastPaint_.x || r.Bottom() <= lastPaint_.y || r.x >= lastPaint_.Right() ||
        r.y >= lastPaint_.Bottom())
    {
        return;
    }
    const bool hot = hot_ == &node, focus = focus_ == &node;
    auto color = [&](const char* key, uint32_t fallback = 0)
    {
        return document_.Color(node.Get(key), fallback);
    };
    const auto bg = color("bkcolor", color("normalcolor"));
    const auto font = document_.Typeface(node.Get("font"));
    auto ink = color("normaltextcolor", 0xffdce8f4);
    painter.Save(r);
    const auto background = hot && node.enabled ? color("hotcolor", bg) : bg;
    painter.Fill(r, node.active ? color("activecolor", 0xff1b4b50) : background);
    if (!node.enabled)
    {
        ink = color("disabledtextcolor", 0xff7c91a8);
    }
    else if (node.active)
    {
        ink = color("activetextcolor", 0xff77e7d4);
    }
    else if (hot)
    {
        ink = color("hottextcolor", ink);
    }
    if (node.active && node.Get("activeindicator") != "false")
    {
        if (node.style == "sidebar_btn")
        {
            painter.Fill({r.x, r.y, 3, r.h}, ink);
        }
        else
        {
            painter.Fill({r.x, r.Bottom() - 2, r.w, 2}, ink);
        }
    }
    if (node.Number("bordersize") || (focus && node.Interactive()))
    {
        painter.Stroke(r, focus ? 0xff54bcaf : color("bordercolor", 0xff2c4359));
    }
    if (node.widget)
    {
        auto& w = *node.widget;
        w.window = nativeWindow;
        w.scale = nativeScale;
        w.copy = copy;
        w.repaint = [damage = std::weak_ptr<NimRect>(damage_)](NimRect r)
        {
            if (auto dirty = damage.lock(); dirty && r.w > 0 && r.h > 0)
            {
                if (dirty->w <= 0)
                {
                    *dirty = r;
                    return;
                }
                const int left = std::min(dirty->x, r.x), top = std::min(dirty->y, r.y);
                *dirty = {left, top, std::max(dirty->Right(), r.Right()) - left,
                          std::max(dirty->Bottom(), r.Bottom()) - top};
            }
        };
        w.Paint(painter, hot, focus, node.enabled);
        if (w.Animated())
        {
            animated_.push_back(node.widget);
        }
    }
    else if (node.grid)
    {
        node.grid->Paint(painter, r);
    }
    else if (node.tag == "WSVisual")
    {
        PaintChart(painter, node);
    }
    else if (node.Editable())
    {
        node.PaintEdit(painter, focus, font.size, ink);
    }
    else
    {
        const int y = r.y + r.h / 2;
        if (node.tag == "WSCheck")
        {
            NimRect box{r.x + 2, y - 7, 14, 14};
            painter.Fill(box, node.checked ? 0xff219b8c : 0xff101d2e);
            painter.Stroke(box, node.checked ? 0xff6adecc : 0xff628098);
            if (node.checked)
            {
                painter.Line(r.x + 4, y, r.x + 8, y + 3, 0xffffffff, 2);
                painter.Line(r.x + 8, y + 3, r.x + 14, y - 4, 0xffffffff, 2);
            }
        }
        else if (node.tag == "WSRadio")
        {
            painter.Arc(r.x + 9, y, 7, 0, 6.284, node.checked ? 0xff66e7d4 : 0xff6993b2);
            painter.Arc(r.x + 9, y, 6, 0, 6.284, 0xff152537);
            if (node.checked)
            {
                painter.Arc(r.x + 9, y, 4, 0, 6.284, 0xff66e7d4);
            }
        }
        else if (customDraw && node.children.empty())
        {
            customDraw(painter, node);
        }
        auto padding = node.Insets("textpadding");
        if (node.tag == "WSSelect")
        {
            const int x = r.Right() - 10;
            painter.Line(x - 3, y - 1, x, y + 2, 0xff8ac9cd);
            painter.Line(x, y + 2, x + 3, y - 1, 0xff8ac9cd);
            padding = {6, 0, 16, 0};
        }
        auto align = node.Get("align");
        painter.Text({r.x + padding.left, r.y + padding.top, r.w - padding.left - padding.right,
                      r.h - padding.top - padding.bottom},
                     node.text, ink, node.tag == "WSSelect" ? 13 : font.size,
                     align.rfind("center", 0) == 0 ? 1 : 0, font.bold);
    }
    for (size_t i = 0; i < node.children.size(); ++i)
    {
        if (node.tag != "TabBox" || node.tab == static_cast<int>(i))
        {
            PaintNode(painter, *node.children[i]);
        }
    }
    if (node.maxY)
    {
        const int h = std::min(r.h, std::max(20, r.h * r.h / (r.h + node.maxY)));
        painter.Fill({r.Right() - 6, r.y + (r.h - h) * node.scrollY / node.maxY, 5, h}, 0xff43647d);
    }
    if (node.maxX)
    {
        const int w = std::min(r.w, std::max(20, r.w * r.w / (r.w + node.maxX)));
        painter.Fill({r.x + (r.w - w) * node.scrollX / node.maxX, r.Bottom() - 6, w, 5}, 0xff43647d);
    }
    painter.Restore();
}

// 对话框和下拉面板使用单窗口浮层，焦点只在控件树内切换。
void NimScene::Draw(NimCanvas& painter)
{
    // 只有布局、弹层或整窗失效时才重排控件树。局部更新保留其他区域的动画。
    const NimRect client{0, 0, width, height};
    const bool full = dirty || *refresh_ || !damage_->w || popup_ || dialog ||
                      WSOverlay::Active(nativeWindow) || WSInspector::Enabled(nativeWindow);
    lastPaint_ = full ? client : *damage_;
    *damage_ = {};
    *refresh_ = false;
    dirty = false;
    if (full)
    {
        animated_.clear();
        Arrange(width, height);
    }
    else
    {
        animated_.erase(std::remove_if(animated_.begin(), animated_.end(),
                                       [&](const auto& weak)
                                       {
                                           auto w = weak.lock();
                                           if (!w)
                                           {
                                               return true;
                                           }
                                           auto a = w->Bounds();
                                           return a.Right() > lastPaint_.x && a.Bottom() > lastPaint_.y &&
                                                  a.x < lastPaint_.Right() && a.y < lastPaint_.Bottom();
                                       }),
                        animated_.end());
    }
    WSInspector::Begin(nativeWindow, lastPaint_);
    painter.Save(lastPaint_);
    painter.Fill({0, 0, width, height}, 0xff0b1421);
    if (root)
    {
        PaintNode(painter, *root);
    }
    if (dialog)
    {
        painter.Fill({0, 0, width, height}, 0xa0060f1d);
        PaintNode(painter, *dialog);
        painter.Stroke(dialog->rect, 0xff416079);
    }
    if (popup_)
    {
        DrawList(painter);
    }
    WSOverlay::Paint(nativeWindow, painter, client);
    WSInspector::End(nativeWindow, painter, client);
    painter.Restore();
}

void NimScene::DrawList(NimCanvas& painter)
{
    painter.Fill(list_, 0xff17283c);
    for (int i = first_; i < int(popup_->items.size()) && i - first_ < list_.h / 29; ++i)
    {
        NimRect item{list_.x, list_.y + 29 * (i - first_), list_.w, 29};
        if (i == over_ || i == popup_->index)
        {
            painter.Fill(item, i == over_ ? 0xff2c4d64 : 0xff1b4b50);
        }
        painter.Text(item.Inset(6, 0), popup_->items[i], i == popup_->index ? 0xff77e7d4 : 0xffdce8f4, 13);
    }
    painter.Stroke(list_, 0xff416079);
}
