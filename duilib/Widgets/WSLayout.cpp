#include "WSLayout.h"
#include "WSMetadata.h"
#include <numeric>
#include <tuple>
#include <sstream>

NimRect WSWidget::Measure(NimRect available) const
{
    const auto* info = WSMetadata::Find(tag);
    auto length = [&](const wchar_t* preferred, const wchar_t* fallback, const wchar_t* minimum,
                      const wchar_t* maximum, int natural, int room)
    {
        int low = std::clamp(Integer(minimum), 0, 32767);
        int high = std::clamp(Integer(maximum, 32767), low, 32767);
        const bool content = Get(preferred) == L"auto" || (Get(preferred).empty() && Get(fallback) == L"auto");
        const int measured = preferred == std::wstring_view(L"layoutwidth") ? contentSize_.w : contentSize_.h;
        int size = std::clamp(
            content && measured > 0 ? measured : Integer(preferred, Integer(fallback, natural)), low, high);
        return room < 0 ? size : std::min(room, size);
    };
    return {0, 0,
            length(L"layoutwidth", L"width", L"minwidth", L"maxwidth", info ? info->width : 120, available.w),
            length(L"layoutheight", L"height", L"minheight", L"maxheight", info ? info->height : theme.row,
                   available.h)};
}

WSLayoutItem WSLayoutItem::From(const WSWidget& child, NimRect available)
{
    WSLayoutItem item;
    item.preferred = child.Measure(available);
    item.minWidth = std::clamp(child.Integer(L"minwidth"), 0, 32767);
    item.minHeight = std::clamp(child.Integer(L"minheight"), 0, 32767);
    item.maxWidth = std::clamp(child.Integer(L"maxwidth", 32767), item.minWidth, 32767);
    item.maxHeight = std::clamp(child.Integer(L"maxheight", 32767), item.minHeight, 32767);
    item.columnSpan = std::clamp(child.Integer(L"colspan", 1), 1, 256);
    item.rowSpan = std::clamp(child.Integer(L"rowspan", 1), 1, 256);
    item.alignX = child.Get(L"alignx", L"stretch");
    item.alignY = child.Get(L"aligny", L"stretch");
    item.anchors = child.Get(L"anchors", L"left|top");
    item.before = std::clamp(child.Integer(L"spacebefore"), 0, 32767);
    item.after = std::clamp(child.Integer(L"spaceafter"), 0, 32767);
    item.visible = child.Flag(L"visible", true);
    return item;
}

NimRect WSLayoutItem::Fit(NimRect allocation) const
{
    if (!visible || allocation.w <= 0 || allocation.h <= 0)
    {
        return {};
    }
    auto align = [](const std::wstring& value, int desired, int minimum, int maximum, int& start, int& size)
    {
        const bool stretch = value.empty() || value == L"stretch";
        int result = std::min(size, std::clamp(stretch ? size : desired, minimum, std::max(minimum, maximum)));
        if (value == L"center")
        {
            start += (size - result) / 2;
        }
        if (value == L"end")
        {
            start += size - result;
        }
        size = result;
    };
    align(alignX, preferred.w, minWidth, maxWidth, allocation.x, allocation.w);
    align(alignY, preferred.h, minHeight, maxHeight, allocation.y, allocation.h);
    return allocation;
}

bool WSLayout::Automatic(const std::wstring& mode)
{
    return mode == L"horizontal" || mode == L"vertical" || mode == L"grid" || mode == L"flow" ||
           mode == L"form" || mode == L"stack" || mode == L"anchor";
}

bool WSLayout::Tracks(const std::wstring& text)
{
    if (!text.empty() && text.back() == L'|')
    {
        return false;
    }
    std::wistringstream input(text);
    for (std::wstring part; std::getline(input, part, L'|');)
    {
        if (part == L"*")
        {
            continue;
        }
        if (!part.empty() && part.back() == L'*')
        {
            part.pop_back();
        }
        int value;
        std::wistringstream in(part);
        if (!(in >> value) || !in.eof() || value < 1 || value > 32767)
        {
            return false;
        }
    }
    return true;
}

// 正数为固定尺寸，负数绝对值为伸缩权重。先保留最小尺寸，再把触及上限的余量分给其他项。
std::vector<int> WSLayout::Distribute(const std::vector<int>& tracks, const std::vector<int>& minimum,
                                      const std::vector<int>& maximum, int available)
{
    const size_t count = tracks.size();
    std::vector<int> result(count), capacity(count), weights(count);
    int remaining = std::max(0, available);
    int64_t lowTotal = 0, fixed = 0;
    for (size_t i = 0; i < count; ++i)
    {
        int low = i < minimum.size() ? std::clamp(minimum[i], 0, 32767) : 0;
        int high = i < maximum.size() ? std::clamp(maximum[i], low, 32767) : 32767;
        result[i] = low;
        lowTotal += low;
        capacity[i] = tracks[i] > 0 ? std::clamp(tracks[i], low, high) - low : high - low;
        if (tracks[i] > 0)
        {
            fixed += capacity[i];
        }
        else
        {
            weights[i] = -std::clamp(tracks[i], -32767, -1);
        }
    }
    if (lowTotal > remaining)
    {
        for (auto& v : result)
        {
            const int old = v;
            v = lowTotal ? int(int64_t(remaining) * old / lowTotal) : 0;
            remaining -= v;
            lowTotal -= old;
        }
        return result;
    }
    remaining -= int(lowTotal);
    int reserve = int(std::min<int64_t>(fixed, remaining));
    remaining -= reserve;
    for (size_t i = 0; i < count && fixed; ++i)
    {
        if (tracks[i] > 0)
        {
            int add = int(int64_t(reserve) * capacity[i] / fixed);
            result[i] += add;
            reserve -= add;
            fixed -= capacity[i];
        }
    }
    while (remaining > 0)
    {
        int64_t total = std::accumulate(weights.begin(), weights.end(), int64_t(0));
        if (!total)
        {
            break;
        }
        int pool = remaining;
        for (size_t i = 0; i < count && total; ++i)
        {
            if (weights[i] == 0)
            {
                continue;
            }
            int portion = int(int64_t(pool) * weights[i] / total);
            int add = std::min(portion, capacity[i]);
            result[i] += add;
            remaining -= add;
            pool -= portion;
            total -= weights[i];
            capacity[i] -= add;
            if (!capacity[i])
            {
                weights[i] = 0;
            }
        }
    }
    return result;
}

bool WSLayoutItem::operator==(const WSLayoutItem& other) const
{
    auto values = [](const WSLayoutItem& item)
    {
        return std::tie(item.preferred.x, item.preferred.y, item.preferred.w, item.preferred.h, item.minWidth,
                        item.minHeight, item.maxWidth, item.maxHeight, item.columnSpan, item.rowSpan,
                        item.before, item.after, item.visible, item.alignX, item.alignY, item.anchors);
    };
    return values(*this) == values(other);
}
