#include "WSAccessibleAdapter.h"
#include "duilib/Widgets/WSControls.h"
#include "duilib/Widgets/WSChartStorage.h"
#include "duilib/Plugins/WSPluginInternal.h"
#include <limits>
#include <sstream>

using WSRole = WSAccessibleRole;
using WSAct = WSAccessibleAction;

const wchar_t* WSAccessibility::RoleName(WSRole role)
{
    static const wchar_t* names[] = {L"window",   L"group", L"button", L"switch", L"slider", L"spin",
                                     L"text",     L"edit",  L"table",  L"tree",   L"cell",   L"chart",
                                     L"progress", L"list",  L"tab",    L"item"};
    auto index = size_t(role);
    return index < std::size(names) ? names[index] : L"group";
}

WSRole WSAccessibility::Role(const std::wstring& token, WSRole fallback)
{
    for (int i = 1; i <= int(WSRole::Item); ++i)
    {
        if (token == RoleName(WSRole(i)))
        {
            return WSRole(i);
        }
    }
    return fallback;
}

NimRect WSAccessibleAdapter::Screen(NimRect r, double scale, NimRect origin)
{
    auto result = WSScreen{{}, scale}.ToPixels(r);
    result.x += origin.x;
    result.y += origin.y;
    return result;
}

WSAccessibleNode WSAccessibleAdapter::Describe(WSWidget& w)
{
    WSAccessibleNode node;
    auto& state = node.state;
    state.enabled = w.Flag(L"enabled", true) && (!w.Command() || w.Command()->Enabled());
    state.focusable = w.TabStop();
    state.focused = WSWidget::Focused(w.window).get() == &w;
    state.password = w.Flag(L"password") || w.Flag(L"passwordmode");
    state.readOnly = w.Flag(L"readonly");
    node.automationId = w.Get(L"name");
    node.name = w.Get(L"accessibleName");
    node.description = w.Get(L"accessibleDescription", w.Get(L"tooltip"));
    node.unit = w.Get(L"accessibleUnit", w.Get(L"unit"));
    node.role = WSRole::Group;
    if (auto* numeric = dynamic_cast<WSNumeric*>(&w))
    {
        node.role = numeric->Range() ? WSRole::Group : w.tag == L"WSSpinBox" ? WSRole::Spin : WSRole::Slider;
        node.minimum = numeric->min_;
        node.maximum = numeric->max_;
        node.current = numeric->low_;
        node.step = numeric->step_;
        node.value = WSWidget::Format(node.current, numeric->precision_);
        if (numeric->Range())
        {
            node.columns = 2;
            node.value += L" – " + WSWidget::Format(numeric->high_, numeric->precision_);
        }
    }
    else if (auto* table = dynamic_cast<WSTable*>(&w))
    {
        node.role = table->IsTree() ? WSRole::Tree : WSRole::Table;
        node.columns = int(w.items.size());
        node.rows = table->Count();
        node.row = table->VisualRow(table->selected);
        node.column = table->column_;
        state.readOnly |= !w.Flag(L"editable", w.tag == L"WSPropertyGrid");
        node.value = std::to_wstring(node.rows) + L" × " + std::to_wstring(node.columns);
        if (node.row >= 0 && node.column >= 0 && !state.password)
        {
            auto row = table->Row(table->selected);
            if (node.column < int(row.size()))
            {
                node.value += L" " + row[node.column];
            }
        }
    }
    else if (auto* chart = dynamic_cast<WSChart*>(&w))
    {
        node.role = WSRole::Chart;
        node.state.readOnly = true;
        node.value = w.Get(L"title");
        for (const auto& series : chart->data_->lines)
        {
            if (!series.visible)
            {
                continue;
            }
            if (!node.value.empty())
            {
                node.value += L"；";
            }
            node.value += series.name + L" · " + std::to_wstring(series.points.size()) + L" 点";
            if (!series.y.minimum.empty())
            {
                node.value += L" · " + WSWidget::Format(series.y.minimum.front().second) + L" – " +
                              WSWidget::Format(series.y.maximum.front().second);
            }
        }
        if (node.description.empty())
        {
            node.description = node.value;
        }
    }
    else if (auto* editor = dynamic_cast<WSEditor*>(&w))
    {
        node.role = WSRole::Edit;
        node.value = w.text;
        node.caret = editor->document_.cursor.caret;
        node.anchor = editor->document_.cursor.anchor;
    }
    else if (auto* editor = dynamic_cast<WSCodeEditor*>(&w))
    {
        node.role = WSRole::Edit;
        node.value = w.text;
        node.caret = editor->document_.cursor.caret;
        node.anchor = editor->document_.cursor.anchor;
        state.multiline = true;
    }
    else if (auto* action = dynamic_cast<WSActionButton*>(&w))
    {
        node.role = w.tag == L"WSToggleButton" ? WSRole::Switch : WSRole::Button;
        state.checked = action->Checked();
    }
    else if (auto* actions = dynamic_cast<WSActions*>(&w))
    {
        node.role = w.tag == L"WSSwitch" ? WSRole::Switch : WSRole::List;
        state.checked = actions->checked;
        if (node.role == WSRole::List)
        {
            node.rows = int(w.items.size());
            node.row = w.selected;
        }
    }
    else if (w.tag == L"WSTabBar" || w.tag == L"WSMdiArea" || w.tag == L"WSToolBox")
    {
        node.role = WSRole::Tab;
        node.rows = int(w.items.size());
        node.row = w.selected;
    }
    else if (w.tag == L"WSProgressRing" || w.tag == L"WSProgressBar")
    {
        node.role = WSRole::Progress;
        state.readOnly = true;
        node.current = w.Number(L"value");
        node.minimum = w.Number(L"min");
        node.maximum = w.Number(L"max", 100);
        node.value = w.Get(L"value");
    }
    else if (auto* plugin = dynamic_cast<WSPluginWidget*>(&w))
    {
        WSAccessibleV1 info{};
        if (plugin->Query(info))
        {
            try
            {
                node.role = WSAccessibility::Role(WSPluginRegistry::Wide(info.role), node.role);
                if (node.name.empty())
                {
                    node.name = WSPluginRegistry::Wide(info.name);
                }
                if (node.description.empty())
                {
                    node.description = WSPluginRegistry::Wide(info.description);
                }
                if (node.unit.empty())
                {
                    node.unit = WSPluginRegistry::Wide(info.unit);
                }
                node.value = WSPluginRegistry::Wide(info.value);
                node.minimum = info.minimum;
                node.maximum = info.maximum;
                node.current = info.current;
                node.step = info.step;
                state.readOnly |= info.readOnly != 0;
                state.checked = info.checked != 0;
            }
            catch (...)
            {
                node.role = WSRole::Group;
            }
        }
    }
    else if (!w.text.empty())
    {
        node.role = WSRole::Text;
    }
    node.role = WSAccessibility::Role(w.Get(L"accessibleRole"), node.role);
    if (node.name.empty() && node.role != WSRole::Edit && !state.password)
    {
        node.name = w.text;
    }
    if (node.name.empty())
    {
        node.name = w.Get(L"placeholder", node.automationId);
    }
    if (node.name.empty())
    {
        auto* info = WSMetadata::Find(w.tag);
        node.name = info ? info->label : w.tag;
    }
    if (node.role == WSRole::Edit && !state.password)
    {
        node.caret = std::min(node.caret, node.value.size());
        node.anchor = std::min(node.anchor, node.value.size());
    }
    if (state.password)
    {
        node.value.clear();
        node.caret = node.anchor = 0;
    }
    return node;
}

uint32_t WSAccessibleAdapter::ChildCount(const WSAccessibleNode& node)
{
    if (node.role == WSRole::Table || node.role == WSRole::Tree)
    {
        return uint32_t(std::min<int64_t>(2147483647, int64_t(node.rows) * node.columns));
    }
    if (node.role == WSRole::List || node.role == WSRole::Tab)
    {
        return uint32_t(node.rows);
    }
    return node.role == WSRole::Group && node.columns == 2 ? 2 : 0;
}

WSAccessibleNode WSAccessibleAdapter::Virtual(WSWidget& w, const WSAccessibleNode& parent, uint32_t part,
                                              double scale, NimRect origin)
{
    WSAccessibleNode n;
    n.id = parent.id + part;
    n.parent = parent.id;
    n.depth = parent.depth + 1;
    n.state.enabled = parent.state.enabled;
    n.state.readOnly = parent.state.readOnly;
    n.state.focusable = true;
    n.automationId = parent.automationId + L"." + std::to_wstring(part);
    if (auto* num = dynamic_cast<WSNumeric*>(&w); num && num->Range() && part <= 2)
    {
        bool upper = part == 2;
        n.role = WSRole::Slider;
        n.name = parent.name + (upper ? L" 上限" : L" 下限");
        n.current = upper ? num->high_ : num->low_;
        n.minimum = upper ? num->low_ + num->gap_ : num->min_;
        n.maximum = upper ? num->max_ : num->high_ - num->gap_;
        n.step = num->step_;
        n.unit = parent.unit;
        n.value = WSWidget::Format(n.current, num->precision_);
        auto track = num->Track();
        n.bounds = Screen({num->Position(n.current) - 10, track.y - 8, 20, 20}, scale, origin);
        n.state.focused = parent.state.focused && num->part_ == int(part - 1);
    }
    else if (auto* table = dynamic_cast<WSTable*>(&w); table && parent.columns > 0)
    {
        n.role = WSRole::Cell;
        n.state.password = parent.state.password;
        n.row = int(part - 1) / parent.columns;
        n.column = int(part - 1) % parent.columns;
        int index = table->Id(n.row);
        if (index < 0 || n.column >= int(w.items.size()))
        {
            return {};
        }
        n.name = w.items[n.column] + L" " + std::to_wstring(n.row + 1);
        auto record = table->Row(index);
        if (n.column < int(record.size()) && !parent.state.password)
        {
            n.value = record[n.column];
        }
        n.state.selected = index == table->selected;
        n.state.focused = parent.state.focused && n.state.selected && n.column == table->column_;
        n.state.readOnly |= table->Delegate(index, n.column).type == WSItemDelegate::Kind::ReadOnly;
        if (table->IsTree() && n.column == 0)
        {
            auto level = table->Depth(index);
            n.depth += level;
            n.value.erase(0, level);
            n.state.expandable = index + 1 < table->count_ && table->Depth(index + 1) > level;
            n.state.expanded = n.state.expandable && !table->folded_.count(index);
        }
        auto pos = n.row < table->Pinned() ? n.row : n.row - table->first_;
        n.state.offscreen = true;
        if ((n.row < table->Pinned() || pos >= table->Pinned()) && pos <= table->Page() &&
            n.column < int(table->cells_.size()))
        {
            auto r = table->cells_[n.column];
            r.y = w.Bounds().y + table->Header() + pos * w.theme.row;
            r.h = std::min(w.theme.row, w.Bounds().Bottom() - r.y);
            if (r.w > 0 && r.h > 0)
            {
                n.bounds = Screen(r, scale, origin);
                n.state.offscreen = r.x >= w.Bounds().Right() || r.Right() <= w.Bounds().x;
            }
        }
    }
    else if (part <= w.items.size())
    {
        n.role = WSRole::Item;
        n.name = w.items[part - 1];
        n.row = int(part - 1);
        n.state.selected = n.row == w.selected;
        n.state.focused = n.state.selected && parent.state.focused;
        n.bounds = parent.bounds;
        if (auto* actions = dynamic_cast<WSActions*>(&w); actions && part <= actions->cells_.size())
        {
            n.bounds = Screen(actions->cells_[part - 1], scale, origin);
        }
    }
    else
    {
        return {};
    }
    return n;
}

std::vector<NimRect> WSAccessibleAdapter::TextBounds(WSWidget& w, int first, int last)
{
    first = std::clamp(first, 0, int(w.text.size()));
    last = std::clamp(last, first, int(w.text.size()));
    const auto& box = w.Bounds();
    std::vector<NimRect> result;
    auto add = [&](int x, int y, int end, int height)
    {
        int left = std::max(box.x, x), right = std::min(box.Right(), std::max(x + 1, end));
        if (right > left && y < box.Bottom() && y + height > box.y)
        {
            int top = std::max(y, box.y);
            result.push_back({left, top, right - left, std::min(y + height, box.Bottom()) - top});
        }
    };
    if (auto* editor = dynamic_cast<WSEditor*>(&w))
    {
        auto caret = w.InputCaret();
        add(editor->line_.ScreenX(first), caret.y, editor->line_.ScreenX(last), caret.h);
    }
    else if (auto* code = dynamic_cast<WSCodeEditor*>(&w))
    {
        int h = w.theme.font + 9;
        int origin = box.x + 50 - code->horizontal_ * code->advance_;
        const int bottom = std::min(code->first_ + code->Page(), int(code->starts_.size()) - 1);
        for (int row = std::max(code->Row(first), code->first_); row <= bottom; ++row)
        {
            int start = int(code->starts_[row]), end = int(code->End(row));
            if (start > last || (start == last && last > first))
            {
                break;
            }
            const int x = origin + code->Columns(start, std::max(start, first)) * code->advance_;
            const int right = origin + code->Columns(start, std::min(end, last)) * code->advance_;
            add(std::max(x, box.x + 46), box.y + (row - code->first_) * h, right, h);
        }
    }
    return result;
}

int WSAccessibleAdapter::TextOffset(WSWidget& w, int x, int y)
{
    if (auto* editor = dynamic_cast<WSEditor*>(&w))
    {
        return int(std::min(editor->line_.Hit(x), w.text.size()));
    }
    if (auto* code = dynamic_cast<WSCodeEditor*>(&w))
    {
        int row = std::clamp(code->first_ + (y - w.Bounds().y) / (w.theme.font + 9), 0,
                             int(code->starts_.size()) - 1);
        return int(code->Offset(row, code->horizontal_ +
                                         (x - w.Bounds().x - 50 + code->advance_ / 2) / code->advance_));
    }
    return 0;
}

uint32_t WSAccessibleAdapter::Hit(WSWidget& w, int x, int y)
{
    if (auto* table = dynamic_cast<WSTable*>(&w))
    {
        auto row = table->RowAt(y);
        if (row < 0)
        {
            return 0;
        }
        auto column = table->ColumnAt(table->Id(row), x);
        if (column >= 0)
        {
            return uint32_t(row * w.items.size() + column + 1);
        }
    }
    if (auto* num = dynamic_cast<WSNumeric*>(&w); num && num->Range())
    {
        return std::abs(x - num->Position(num->low_)) <= std::abs(x - num->Position(num->high_)) ? 1 : 2;
    }
    return 0;
}

bool WSAccessibleAdapter::Apply(WSWidget& w, const WSAccessibleNode& node, WSAct action,
                                const std::wstring& value, int first, int last)
{
    if (node.state.readOnly &&
        (action == WSAct::SetValue || action == WSAct::Increase || action == WSAct::Decrease))
    {
        return false;
    }
    if (action == WSAct::Focus)
    {
        if (auto* numeric = dynamic_cast<WSNumeric*>(&w); numeric && numeric->Range())
        {
            numeric->part_ = uint32_t(node.id) == 2 ? 1 : 0;
            numeric->Refresh();
            return true;
        }
        if (node.role == WSRole::Cell || node.role == WSRole::Item)
        {
            action = WSAct::Select;
        }
    }
    if (auto* plugin = dynamic_cast<WSPluginWidget*>(&w))
    {
        static const wchar_t* names[] = {L"focus",    L"invoke",         L"toggle",      L"setValue",
                                         L"increase", L"decrease",       L"select",      L"expand",
                                         L"collapse", L"scrollIntoView", L"setSelection"};
        if (size_t(action) >= std::size(names))
        {
            return false;
        }
        if (plugin->Perform(names[size_t(action)], value))
        {
            return true;
        }
        if (action == WSAct::Increase || action == WSAct::Decrease)
        {
            double next = node.current + (action == WSAct::Increase ? node.step : -node.step);
            if (next < node.minimum || next > node.maximum)
            {
                return false;
            }
            std::wostringstream number;
            number.imbue(std::locale::classic());
            number << next;
            return plugin->Perform(L"setValue", number.str());
        }
        return false;
    }
    if (auto* numeric = dynamic_cast<WSNumeric*>(&w))
    {
        if (action != WSAct::SetValue && action != WSAct::Increase && action != WSAct::Decrease)
        {
            return false;
        }
        if (numeric->Range() && uint32_t(node.id) == 0)
        {
            return false;
        }
        auto next = action == WSAct::SetValue
                        ? WSWidget::Parse(value, std::numeric_limits<double>::quiet_NaN())
                        : node.current + (action == WSAct::Increase ? node.step : -node.step);
        if (!std::isfinite(next) || next < node.minimum || next > node.maximum)
        {
            return false;
        }
        numeric->part_ = numeric->Range() && uint32_t(node.id) == 2 ? 1 : 0;
        numeric->Commit(numeric->part_, next);
        w.InvalidatePaint(w.Bounds());
        w.Publish({L"commit", numeric->part_, -1,
                   WSWidget::Format(numeric->part_ ? numeric->high_ : numeric->low_, numeric->precision_),
                   numeric->low_, numeric->high_});
        return true;
    }
    if (auto* table = dynamic_cast<WSTable*>(&w); table && node.role == WSRole::Cell)
    {
        auto row = table->Id(node.row);
        if (row < 0)
        {
            return false;
        }
        if (action == WSAct::Expand || action == WSAct::Collapse)
        {
            if (!node.state.expandable)
            {
                return false;
            }
            if (action == WSAct::Expand)
            {
                table->folded_.erase(row);
            }
            else
            {
                table->folded_.insert(row);
            }
            table->Rebuild();
            w.Refresh();
            w.Publish({action == WSAct::Expand ? L"expand" : L"collapse", row});
            return true;
        }
        if (action == WSAct::SetValue)
        {
            if (!table->UpdateCell(row, node.column, value))
            {
                return false;
            }
            w.Publish({L"edit", row, node.column, value});
            return true;
        }
        if (action != WSAct::ScrollIntoView && action != WSAct::Select && action != WSAct::Invoke)
        {
            return false;
        }
        table->ScrollToRow(row);
        if (node.column >= table->frozen_ && (node.state.offscreen || node.column < table->left_))
        {
            table->left_ = node.column;
        }
        if (action != WSAct::ScrollIntoView)
        {
            table->selected = row;
            table->column_ = node.column;
            table->SelectRecord(false);
            w.Publish({L"select", row, node.column, node.value});
        }
        w.Refresh();
        return true;
    }
    if (auto* actions = dynamic_cast<WSActions*>(&w); actions && node.role == WSRole::Item)
    {
        if (action != WSAct::Select && action != WSAct::Invoke)
        {
            return false;
        }
        if (node.row < 0 || node.row >= int(w.items.size()))
        {
            return false;
        }
        actions->selected = node.row;
        actions->props_[L"index"] = std::to_wstring(node.row);
        actions->Refresh();
        actions->Publish({L"command", node.row, actions->page_, node.name});
        return true;
    }
    if (auto* space = dynamic_cast<WSWorkspace*>(&w); space && node.role == WSRole::Item)
    {
        if (action != WSAct::Select && action != WSAct::Invoke)
        {
            return false;
        }
        space->Reopen(node.row);
        w.Publish({L"select", node.row, -1, node.name});
        return true;
    }
    if (node.role == WSRole::Edit)
    {
        auto* single = dynamic_cast<WSEditor*>(&w);
        auto* multi = dynamic_cast<WSCodeEditor*>(&w);
        if (action == WSAct::SetSelection && (single || multi))
        {
            if (first < 0 || last < 0 || size_t(first) > w.text.size() || size_t(last) > w.text.size())
            {
                return false;
            }
            auto& cursor = single ? single->document_.cursor : multi->document_.cursor;
            cursor.anchor = first;
            cursor.caret = last;
            if (multi)
            {
                multi->Reveal();
            }
            w.Refresh();
            return true;
        }
        if (action == WSAct::SetValue && (single || multi))
        {
            auto normalized = WSInputMethod::Normalize(value, multi != nullptr);
            if (auto* field = dynamic_cast<WSInputField*>(&w); field && !field->Accept(normalized, true))
            {
                return false;
            }
            if (value.size() > size_t(std::max(1, w.Integer(L"maxlength", multi ? 1048576 : 4096))))
            {
                return false;
            }
            w.Set(L"text", normalized);
            w.Publish({multi ? L"change" : L"input", -1, -1, w.text});
            return true;
        }
    }
    if (action == WSAct::Invoke || action == WSAct::Toggle)
    {
        if (auto* button = dynamic_cast<WSActionButton*>(&w))
        {
            button->Activate();
            return true;
        }
        WSInput input{WSInput::Type::Key};
        input.key = WSInput::Key::Enter;
        return w.Input(input);
    }
    return false;
}
