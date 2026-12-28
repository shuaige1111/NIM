#include "Scene.h"

// 先区分滚动条、表头和数据区，再把选中行回传给宿主。
void NimScene::GridPress(NimCanvas& painter, NimNode& node, int x, int y, bool twice, bool right)
{
    auto& grid = *node.grid;
    x -= node.rect.x;
    y -= node.rect.y;
    if ((x >= grid.width_ && grid.maxY_) || (y >= grid.head_ + grid.height_ && grid.maxX_))
    {
        bool horizontal = y >= grid.head_ + grid.height_ && grid.maxX_;
        auto thumb = grid.Thumb(horizontal);
        grid.drag = horizontal ? 1 : 2;
        grid.start = horizontal ? x : y;
        grid.initial = horizontal ? grid.x_ : grid.y_;
        if (!thumb.Has(x, y))
        {
            if (horizontal)
            {
                grid.x_ = std::clamp(grid.x_ + (x < thumb.x ? -grid.width_ : grid.width_), 0, grid.maxX_);
            }
            else
            {
                grid.Scroll((y < thumb.y ? -1 : 1) * std::max(1, grid.height_ / grid.line_), false);
            }
            grid.drag = 0;
        }
        return;
    }
    int column = grid.Column(x);
    if (y < grid.head_)
    {
        int edge = grid.Border(x);
        if (edge >= 0)
        {
            if (twice)
            {
                grid.Fit(painter, edge);
            }
            else
            {
                grid.resize = edge;
                grid.start = x;
                grid.initial = grid.edges_[edge + 1] - grid.edges_[edge];
            }
        }
        else if (column >= 0 && !right && !twice && sort)
        {
            sort(node, column);
        }
        return;
    }
    int row = grid.Row(y);
    if (row < 0 || column < 0)
    {
        return;
    }
    grid.selected = row;
    if (pick)
    {
        pick(node, column, twice, right);
    }
}

void NimScene::GridMotion(NimNode& node, int x, int y)
{
    auto& grid = *node.grid;
    x -= node.rect.x;
    y -= node.rect.y;
    if (grid.resize >= 0)
    {
        grid.Resize(grid.resize, grid.initial + x - grid.start);
        dirty = true;
    }
    if (grid.drag)
    {
        bool horizontal = grid.drag == 1;
        auto thumb = grid.Thumb(horizontal);
        int track = horizontal ? grid.width_ - thumb.w : grid.height_ - thumb.h;
        if (track > 0)
        {
            int limit = horizontal ? grid.maxX_ : grid.maxY_;
            int position = std::clamp(
                grid.initial + grid.Ratio((horizontal ? x : y) - grid.start, limit, track), 0, limit);
            if (horizontal)
            {
                grid.x_ = position;
            }
            else
            {
                grid.y_ = (position + grid.line_ / 2) / grid.line_ * grid.line_;
            }
            dirty = true;
        }
    }
}

// 按键移动选中行时保持该行完整可见。
void NimScene::GridKey(NimNode& node, const NimInput& event)
{
    using Key = NimInput::Key;
    const auto key = event.key;
    auto& grid = *node.grid;
    if (event.ctrl && key == Key::C && copy)
    {
        return copy(grid.Copy());
    }
    if (key == Key::Right || key == Key::Left)
    {
        return grid.Scroll(key == Key::Right ? 2 : -2, true);
    }
    const int count = grid.table.rows.size();
    if (!count)
    {
        return;
    }
    int step = std::max(1, grid.height_ / grid.line_);
    if (key == Key::Home)
    {
        grid.selected = 0;
    }
    else if (key == Key::End)
    {
        grid.selected = count - 1;
    }
    else if (key == Key::Up || key == Key::Down)
    {
        grid.selected += key == Key::Up ? -1 : 1;
    }
    else if (key == Key::Prev || key == Key::Next)
    {
        grid.selected += key == Key::Prev ? -step : step;
    }
    else if (key != Key::Enter)
    {
        return;
    }
    grid.selected = std::clamp(grid.selected, 0, count - 1);
    grid.y_ = std::clamp(grid.y_, (grid.selected + 1 - step) * grid.line_, grid.selected * grid.line_);
    if (pick)
    {
        pick(node, -1, key == Key::Enter, false);
    }
    return;
}
