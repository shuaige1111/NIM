#include "WSDocuments.h"

void WSDiffViewer::Load()
{
    Compare(Get(L"before"), Get(L"after"));
}

// 通过最长公共子序列对齐增删行。大型输入只按行对照，限制临时内存。
void WSDiffViewer::Compare(const std::wstring& before, const std::wstring& after)
{
    left_ = Split(before, L'\n');
    right_ = Split(after, L'\n');
    for (auto list : {&left_, &right_})
    {
        for (auto& line : *list)
        {
            if (!line.empty() && line.back() == L'\r')
            {
                line.pop_back();
            }
        }
    }
    rows_.clear();
    changed_.clear();
    selected = -1;
    first_ = offset_ = 0;
    int n = int(left_.size()), m = int(right_.size());
    const size_t stride = size_t(m) + 1;
    std::vector<int> length;
    if ((size_t(n) + 1) * stride <= 2000000)
    {
        length.resize((n + 1) * stride);
        for (int i = n - 1; i >= 0; --i)
        {
            for (int j = m - 1; j >= 0; --j)
            {
                size_t k = i * stride + j;
                length[k] = left_[i] == right_[j] ? length[k + stride + 1] + 1
                                                  : std::max(length[k + stride], length[k + 1]);
            }
        }
    }
    for (int i = 0, j = 0; i < n || j < m;)
    {
        if (i < n && j < m && left_[i] == right_[j])
        {
            rows_.push_back({i++, j++});
            continue;
        }
        changed_.push_back(int(rows_.size()));
        auto k = i * stride + j;
        if (j == m || (i < n && !length.empty() && length[k + stride] > length[k + 1]))
        {
            rows_.push_back({i++, -1});
        }
        else if (i == n || (!length.empty() && length[k + 1] > length[k + stride]))
        {
            rows_.push_back({-1, j++});
        }
        else if (length.empty() || length[k + stride + 1] == length[k])
        {
            rows_.push_back({i++, j++});
        }
        else
        {
            rows_.push_back({i++, -1});
        }
    }
    InvalidatePaint(bounds_);
}

bool WSDiffViewer::Next(bool reverse)
{
    if (changed_.empty())
    {
        return false;
    }
    if (reverse)
    {
        auto it = std::lower_bound(changed_.begin(), changed_.end(), selected);
        selected = it == changed_.begin() ? changed_.back() : *std::prev(it);
    }
    else
    {
        auto it = std::upper_bound(changed_.begin(), changed_.end(), selected);
        selected = it == changed_.end() ? changed_.front() : *it;
    }
    first_ = std::max(0, selected - std::max(0, bounds_.h / theme.row - 1) / 2);
    InvalidatePaint(bounds_);
    return true;
}

void WSDiffViewer::Draw(NimCanvas& p)
{
    int w = bounds_.w / 2, h = theme.row;
    for (int side = 0; side < 2; ++side)
    {
        const int x = bounds_.x + side * w;
        NimRect top{x, bounds_.y, w, h};
        p.Fill(top, theme.panel);
        Label(p, top.Inset(10, 0), side ? Get(L"righttitle", L"修改后") : Get(L"lefttitle", L"原文"),
              theme.muted, 0, true);
        for (int i = first_; i < int(rows_.size()) && i - first_ < bounds_.h / h; ++i)
        {
            const auto& row = rows_[i];
            int id = side ? row.right : row.left;
            NimRect cell{x, top.Bottom() + (i - first_) * h, w, h};
            bool change = row.left < 0 || row.right < 0 || left_[row.left] != right_[row.right];
            if (change && id >= 0)
            {
                auto ink = side ? 0xff139169 : theme.error;
                p.Fill(cell, Mix(theme.surface, ink, .14));
                p.Fill({cell.x, cell.y, 3, h}, ink);
            }
            if (i == selected)
            {
                p.Stroke(cell, theme.accent);
            }
            if (id >= 0)
            {
                auto& line = side ? right_[id] : left_[id];
                Label(p, {x + 4, cell.y, 36, h}, std::to_wstring(id + 1), theme.muted, 2);
                Label(p, {x + 50, cell.y, w - 55, h}, line.substr(std::min(size_t(offset_), line.size())));
            }
        }
    }
    p.Fill({bounds_.x + w, bounds_.y, 1, bounds_.h}, theme.line);
}

bool WSDiffViewer::Handle(const WSInput& e)
{
    if (e.type == WSType::Wheel)
    {
        if (e.shift)
        {
            offset_ = std::max(0, offset_ + 4 * e.delta);
        }
        else
        {
            first_ = std::clamp(first_ + e.delta, 0, std::max(0, int(rows_.size()) - 1));
        }
        return true;
    }
    if (e.key == WSKey::Up || e.key == WSKey::Down)
    {
        if (!Next(e.key == WSKey::Up))
        {
            return false;
        }
    }
    else if (e.Click())
    {
        int index = first_ + (e.y - bounds_.y) / theme.row - 1;
        if (index < first_ || index >= int(rows_.size()))
        {
            return false;
        }
        selected = index;
    }
    else
    {
        return false;
    }
    auto row = rows_[selected];
    Emit(L"select", row.left, L"", row.right);
    return true;
}

void WSReportViewer::Load()
{
    SetPages(Split(text, L'\f'));
}

void WSReportViewer::SetPages(std::vector<std::wstring> pages)
{
    pages_ = std::move(pages);
    GoTo(0);
}

void WSReportViewer::GoTo(int page)
{
    selected = std::clamp(page, 0, std::max(0, PageCount() - 1));
    scroll_ = limit_ = 0;
    InvalidatePaint(bounds_);
}

void WSReportViewer::Draw(NimCanvas& p)
{
    auto area = bounds_;
    p.Fill(area, theme.panel);
    auto rect = area.Inset(12, 8);
    rect.h -= theme.row;
    if (rect.w <= 32 || rect.h <= 32 || pages_.empty())
    {
        return;
    }
    WSPainter::Shadow(p, rect, 3, 4, 0x22091e32);
    p.Fill(rect, theme.surface);
    limit_ = std::max(0, p.Paragraph(rect.Inset(16, 14), pages_[selected], theme.ink, scroll_));
    int y = area.Bottom() - theme.row;
    Button(p, {area.x, y, 78, theme.row}, L"上一页", false);
    Label(p, {area.x + 78, y, area.w - 156, theme.row},
          std::to_wstring(selected + 1) + L" / " + std::to_wstring(PageCount()), theme.muted, 1);
    Button(p, {area.Right() - 78, y, 78, theme.row}, L"下一页", false);
}

bool WSReportViewer::Handle(const WSInput& e)
{
    if (pages_.empty())
    {
        return false;
    }
    if (e.type == WSType::Wheel)
    {
        scroll_ = std::clamp(scroll_ + e.delta * theme.row, 0, limit_);
        return true;
    }
    if (e.key == WSKey::Copy && copy)
    {
        copy(pages_[selected]);
        return true;
    }
    int delta = 0;
    if (e.key == WSKey::Left || e.key == WSKey::Right)
    {
        delta = e.key == WSKey::Left ? -1 : 1;
    }
    if (e.Click() && e.y >= bounds_.Bottom() - theme.row)
    {
        delta = e.x < bounds_.x + 78 ? -1 : e.x > bounds_.Right() - 78 ? 1 : 0;
    }
    if (!delta || selected + delta < 0 || selected + delta >= PageCount())
    {
        return false;
    }
    GoTo(selected + delta);
    Emit(L"page", selected);
    return true;
}
