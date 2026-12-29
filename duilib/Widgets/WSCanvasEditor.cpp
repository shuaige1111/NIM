#include "WSCanvasEditor.h"
#include <sstream>

bool WSCanvasEditor::ParsePositions(const std::wstring& text, std::vector<NimRect>& result)
{
    std::vector<NimRect> next;
    for (const auto& entry : Split(text, L';'))
    {
        auto parts = Split(entry, L',');
        if (parts.size() != 4 || next.size() >= 2048)
        {
            return false;
        }
        NimRect rect;
        int* fields[] = {&rect.x, &rect.y, &rect.w, &rect.h};
        for (int n = 0; n < 4; ++n)
        {
            auto value = Parse(parts[n], -1);
            if (value < (n >= 2 ? 1 : 0) || value > 32767 || value != std::floor(value))
            {
                return false;
            }
            *fields[n] = int(value);
        }
        next.push_back(rect);
    }
    result.swap(next);
    return true;
}

void WSCanvasEditor::Load()
{
    selected = std::max(0, Integer(L"index"));
    layoutDirty_ = true;
    slots_.clear();
    arranged_.clear();
    ParsePositions(Get(L"positions"), slots_);
}

void WSCanvasEditor::SetLayoutItems(std::vector<WSLayoutItem> items)
{
    if (layoutItems_ != items)
    {
        layoutDirty_ = true;
        layoutItems_ = std::move(items);
    }
}

bool WSCanvasEditor::UpdateProperty(const std::wstring& key, const std::wstring& value)
{
    layoutDirty_ = true;
    if (key == L"positions")
    {
        return ParsePositions(value, slots_);
    }
    if (key == L"index")
    {
        selected = std::max(0, Integer(key));
        return true;
    }
    return false;
}

void WSCanvasEditor::SetPositions(std::vector<NimRect> positions)
{
    if (!std::equal(slots_.begin(), slots_.end(), positions.begin(), positions.end(),
                    [](const auto& a, const auto& b)
                    {
                        return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
                    }))
    {
        layoutDirty_ = true;
        slots_ = std::move(positions);
    }
}

void WSCanvasEditor::SetPage(int page)
{
    Set(L"index", std::to_wstring(std::max(0, page)));
}

void WSCanvasEditor::PlaceItem(size_t index, NimRect allocation)
{
    arranged_[index] = layoutItems_[index].Fit(allocation);
}

void WSCanvasEditor::Arrange(NimRect rect, size_t count)
{
    // 子项坐标是相对位置，容器整体移动时复用计算结果。
    const bool reusable = !layoutDirty_ && rect.w == bounds_.w && rect.h == bounds_.h && count == childCount_;
    WSWidget::Arrange(rect, count);
    if (reusable)
    {
        return;
    }
    layoutDirty_ = false;
    arranged_.clear();
    auto layout = Get(L"layout");
    if (count && WSLayout::Automatic(layout))
    {
        const int inset = std::clamp(Integer(L"inset"), 0, std::max(0, std::min(rect.w, rect.h) / 2));
        const int gap = std::clamp(Integer(L"gap", 8), 0, 4096);
        NimRect inner{inset, inset, std::max(0, rect.w - inset * 2), std::max(0, rect.h - inset * 2)};
        layoutItems_.resize(count);
        arranged_.resize(count);
        visible_.clear();
        for (size_t i = 0; i < count; ++i)
        {
            if (layoutItems_[i].visible)
            {
                visible_.push_back(i);
            }
        }
        if (visible_.empty())
        {
            return;
        }
        if (layout == L"grid")
        {
            ArrangeGrid(inner, gap);
        }
        else if (layout == L"form" || layout == L"flow")
        {
            ArrangeWrap(inner, gap, layout == L"form");
        }
        else if (layout == L"stack")
        {
            selected = std::clamp(Integer(L"index"), 0, int(count) - 1);
            PlaceItem(selected, inner);
        }
        else if (layout == L"anchor")
        {
            ArrangeAnchors(inner);
        }
        else
        {
            ArrangeLinear(inner, layout == L"vertical", gap);
        }
        return;
    }
    while (slots_.size() < count)
    {
        slots_.push_back({12, 12 + int(slots_.size()) * 42, 168, 34});
    }
}

NimRect WSCanvasEditor::Slot(size_t index) const
{
    const auto& slots = arranged_.empty() ? slots_ : arranged_;
    if (index >= slots.size())
    {
        return {};
    }
    auto r = slots[index];
    r.x += bounds_.x;
    r.y += bounds_.y;
    r.w = std::max(0, std::min(r.w, bounds_.Right() - r.x));
    r.h = std::max(0, std::min(r.h, bounds_.Bottom() - r.y));
    return r;
}

void WSCanvasEditor::Place(size_t index, NimRect rect)
{
    if (index < slots_.size() && rect.x >= 0 && rect.y >= 0 && rect.w > 0 && rect.h > 0)
    {
        layoutDirty_ = true;
        slots_[index] = rect;
        InvalidateArrange();
    }
}

std::wstring WSCanvasEditor::Positions() const
{
    std::wostringstream out;
    for (const auto& r : slots_)
    {
        if (out.tellp() > 0)
        {
            out << L';';
        }
        out << r.x << L',' << r.y << L',' << r.w << L',' << r.h;
    }
    return out.str();
}

void WSCanvasEditor::Draw(NimCanvas& p)
{
    int step = Integer(L"grid");
    if (step >= 4)
    {
        for (int y = bounds_.y; y < bounds_.Bottom(); y += step)
        {
            for (int x = bounds_.x; x < bounds_.Right(); x += step)
            {
                p.Fill({x, y, 1, 1}, theme.line);
            }
        }
    }
}
