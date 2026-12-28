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
    slots_.clear();
    arranged_.clear();
    ParsePositions(Get(L"positions"), slots_);
}

void WSCanvasEditor::Arrange(NimRect rect, size_t count)
{
    WSWidget::Arrange(rect, count);
    arranged_.clear();
    auto layout = Get(L"layout");
    if (count && (layout == L"horizontal" || layout == L"vertical" || layout == L"grid"))
    {
        const int inset = std::clamp(Integer(L"inset"), 0, std::max(0, std::min(rect.w, rect.h) / 2));
        const int gap = std::clamp(Integer(L"gap", 8), 0, 4096);
        NimRect inner{inset, inset, std::max(0, rect.w - inset * 2), std::max(0, rect.h - inset * 2)};
        arranged_.resize(count);
        if (layout == L"grid")
        {
            ArrangeGrid(inner, count, gap);
        }
        else
        {
            ArrangeFlow(inner, count, layout == L"vertical", gap);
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

// 先分配固定尺寸，再按权重分剩余空间。窗口太小时按比例缩小固定项。
void WSCanvasEditor::ArrangeFlow(NimRect area, size_t count, bool vertical, int gap)
{
    const int n = int(count);
    const int length = vertical ? area.h : area.w;
    gap = n > 1 ? std::min(gap, std::max(0, length - n) / (n - 1)) : 0;
    const int room = length - gap * (n - 1);
    auto tracks = Split(Get(L"tracks"));
    std::vector<int> sizes(n, -1);
    int64_t fixed = 0, weights = 0;
    for (int i = 0; i < n; ++i)
    {
        if (i < int(tracks.size()) && !tracks[i].empty())
        {
            auto track = tracks[i];
            bool weighted = track.back() == L'*';
            if (weighted)
            {
                track.pop_back();
            }
            int value = int(std::clamp(Parse(track, 1), 1., 32767.));
            sizes[i] = weighted ? -value : value;
        }
        fixed += std::max(0, sizes[i]);
        weights += std::max(0, -sizes[i]);
    }
    int reserved = std::min<int64_t>(room, fixed);
    int remaining = room - reserved;
    int pos = 0;
    for (int i = 0; i < n; ++i)
    {
        int size = 0;
        if (sizes[i] > 0)
        {
            size = int(int64_t(reserved) * sizes[i] / fixed);
            reserved -= size;
            fixed -= sizes[i];
        }
        else
        {
            size = int(int64_t(remaining) * -sizes[i] / weights);
            remaining -= size;
            weights += sizes[i];
        }
        arranged_[i] = vertical ? NimRect{area.x, area.y + pos, area.w, size}
                                : NimRect{area.x + pos, area.y, size, area.h};
        pos += size + gap;
    }
}

void WSCanvasEditor::ArrangeGrid(NimRect area, size_t count, int gap)
{
    const int cols = std::clamp(Integer(L"columns", 2), 1, 256);
    const int rows = (int(count) + cols - 1) / cols;
    const int dx = cols > 1 ? std::min(gap, std::max(0, area.w - cols) / (cols - 1)) : 0;
    const int dy = rows > 1 ? std::min(gap, std::max(0, area.h - rows) / (rows - 1)) : 0;
    const int w = area.w - (cols - 1) * dx, h = area.h - (rows - 1) * dy;
    for (int i = 0; i < int(count); ++i)
    {
        const int x = i % cols, y = i / cols;
        const int left = int(int64_t(x) * w / cols), top = int(int64_t(y) * h / rows);
        arranged_[i] = {area.x + left + x * dx, area.y + top + y * dy, int(int64_t(x + 1) * w / cols) - left,
                        int(int64_t(y + 1) * h / rows) - top};
    }
}
