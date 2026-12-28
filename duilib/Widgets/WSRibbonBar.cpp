#include "WSActions.h"

// 有子控件时按组分配位置，无子控件时沿用原来的命令列表。
void WSRibbonBar::Arrange(NimRect bounds, size_t children)
{
    WSWidget::Arrange(bounds, children);
    sections_.assign(children, {});
    if (!children)
    {
        return;
    }
    captions_ = Split(Get(L"sections"));
    const auto sizes = Split(Get(L"sectionwidths"));
    pageHeight_ =
        Get(L"pagecaption").empty() ? 0 : std::clamp(Integer(L"pageheight", 28), 0, std::max(0, bounds.h));
    captionHeight_ = captions_.empty()
                         ? 0
                         : std::clamp(Integer(L"captionheight", 20), 0, std::max(0, bounds.h - pageHeight_));
    std::vector<int> widths;
    int64_t total = 0;
    for (size_t i = 0; i < children; ++i)
    {
        int width = i < sizes.size() ? int(std::clamp(Parse(sizes[i], 120), 0., 10000.)) : 120;
        total += width;
        widths.push_back(width);
    }
    int64_t cursor = 0;
    int x = bounds.x;
    for (size_t i = 0; i < children && total > 0; ++i)
    {
        cursor += widths[i];
        int right = bounds.x + int(double(cursor) * std::min<int64_t>(total, bounds.w) / total);
        sections_[i] = {x + 2, bounds.y + pageHeight_ + 2, std::max(0, right - x - 5),
                        std::max(0, bounds.h - pageHeight_ - captionHeight_ - 3)};
        x = right;
    }
}

NimRect WSRibbonBar::Slot(size_t index) const
{
    return index < sections_.size() ? sections_[index] : NimRect{};
}

void WSRibbonBar::Draw(NimCanvas& painter)
{
    if (sections_.empty())
    {
        return WSActions::Draw(painter);
    }
    const auto r = bounds_;
    if (pageHeight_ > 0)
    {
        const int width = Integer(L"pagewidth", 100);
        painter.Fill({r.x, r.y, r.w, pageHeight_}, theme.surface);
        painter.Fill({r.x, r.y + pageHeight_ - 1, r.w, 1}, theme.line);
        const int font = Integer(L"captionfont", theme.font);
        const NimRect tab{r.x, r.y, width, pageHeight_};
        painter.Stroke(tab, theme.line);
        painter.Fill({tab.x + 1, tab.Bottom() - 1, tab.w - 2, 1}, theme.surface);
        painter.Text(tab, Get(L"pagecaption"), theme.accent, font, 1);
    }
    for (size_t i = 0; i < sections_.size(); ++i)
    {
        auto slot = sections_[i];
        if (slot.w <= 0)
        {
            continue;
        }
        if (i < captions_.size())
        {
            painter.Text({slot.x, r.Bottom() - captionHeight_, slot.w, captionHeight_}, captions_[i],
                         theme.muted, Integer(L"captionfont", theme.font), 1);
        }
        if (slot.h > 0)
        {
            painter.Fill({slot.Right() + 2, slot.y + 1, 1, r.Bottom() - slot.y - 5}, theme.line);
        }
    }
    painter.Fill({r.x, r.Bottom() - 1, r.w, 1}, theme.line);
}

bool WSRibbonBar::Handle(const WSInput& event)
{
    if (sections_.empty())
    {
        return WSActions::Handle(event);
    }
    if (event.Click() && event.y < bounds_.y + pageHeight_ && event.x < bounds_.x + Integer(L"pagewidth", 100))
    {
        Emit(event.type == WSType::Double ? L"collapse" : L"page", 0);
        return true;
    }
    return false;
}
