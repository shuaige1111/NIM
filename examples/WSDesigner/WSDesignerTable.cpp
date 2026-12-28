#include "WSDesigner.h"

WSDesigner::Table::Table(const Item& item)
{
    titles = Split(Value(item, L"items"), L'|');
    if (titles.empty())
    {
        auto initial = Definition(item.tag).initial;
        titles = Split(initial[L"items"], L'|');
    }
    widths = Split(Value(item, L"widths"), L'|');
    groups = Split(Value(item, L"headers"), L'|');
    for (auto& line : Split(Value(item, L"rows"), L';'))
    {
        auto cells = Split(line, L'|');
        cells.resize(titles.size());
        rows.push_back(std::move(cells));
    }
}

// 列顺序、分组标题、列宽和每行数据同时更新，避免删列后数据移到错误的标题下。
void WSDesigner::Table::Store(Item& item) const
{
    auto set = [&](const std::wstring& key, const std::wstring& value)
    {
        if (value.empty())
        {
            item.props.erase(key);
        }
        else
        {
            item.props[key] = value;
        }
    };
    set(L"items", Join(titles, L'|'));
    auto sizes = widths;
    if (sizes.size() > titles.size())
    {
        sizes.resize(titles.size());
    }
    set(L"widths", Join(sizes, L'|'));
    auto labels = groups;
    if (labels.size() > titles.size())
    {
        labels.resize(titles.size());
    }
    set(L"headers", Join(labels, L'|'));
    std::vector<std::wstring> lines;
    for (auto& row : rows)
    {
        lines.push_back(Join(row, L'|'));
    }
    set(L"rows", Join(lines, L';'));
    if (Integer(Value(item, L"frozen"), 0) > int(titles.size()))
    {
        item.props[L"frozen"] = std::to_wstring(titles.size());
    }
}

int WSDesigner::Table::Width(int col, int width) const
{
    return col >= 0 && col < int(widths.size()) ? std::clamp(Integer(widths[col], 120), 36, 2000)
                                                : std::max(78, (width - 6) / std::max(1, int(titles.size())));
}

void WSDesigner::BindTable()
{
    for (auto command : {L"addColumn", L"removeColumn", L"addRow", L"removeRow", L"renameColumn"})
    {
        Get(command)->changed = [this, command](const WSChange&)
        {
            EditTable(command);
        };
    }
    Get<WSRenderView>(L"cellInfo")->render = [this](NimCanvas& p, NimRect r)
    {
        auto t = WSThemeManager::Current();
        p.Fill(r, t.surface);
        if (Current() && IsTable(Current()->tag))
        {
            auto table = Table(*Current());
            auto message = L"第 " + std::to_wstring(column_ + 1) + L" 列   /   共 " +
                           std::to_wstring(table.titles.size()) + L" 列";
            p.Text(r.Inset(6, 0), message, t.muted, 13, 1);
        }
    };
}

void WSDesigner::EditTable(const std::wstring& command)
{
    if (!Current() || !IsTable(Current()->tag) || mode_ != 0)
    {
        return;
    }
    auto item = *Current();
    Table table(item);
    if (table.titles.empty())
    {
        return;
    }
    column_ = std::clamp(column_, 0, int(table.titles.size()) - 1);
    if (command == L"renameColumn")
    {
        auto key = std::find(fields_.begin(), fields_.end(), L"columnname");
        ShowField(int(key - fields_.begin()));
        if (focus)
        {
            focus(L"content");
        }
        Get(L"content")->Input({WSInput::Type::Key, 0, 0, 0, WSInput::Key::SelectAll});
        return Status(L"输入新的列名，按回车确认。也可直接双击表头。");
    }
    if (command == L"addColumn")
    {
        const auto count = table.titles.size();
        if (count >= 256)
        {
            return Status(L"已达到 256 列。");
        }
        table.titles.push_back(L"列" + std::to_wstring(count + 1));
        if (!table.widths.empty())
        {
            table.widths.resize(count, L"100");
            table.widths.emplace_back(L"104");
        }
        if (!table.groups.empty())
        {
            table.groups.resize(count + 1);
        }
        for (auto& cells : table.rows)
        {
            cells.emplace_back();
        }
        column_ = int(count);
        row_ = -1;
        int required = 6;
        for (int i = 0; i <= column_; ++i)
        {
            required += table.widths.empty() ? 78 : table.Width(i, item.rect.w);
        }
        item.rect.w = std::min(32767, std::max(item.rect.w, required));
    }
    else if (command == L"removeColumn")
    {
        if (table.titles.size() <= 1)
        {
            return Status(L"表格至少保留一列。");
        }
        auto erase = [this](auto& values)
        {
            if (column_ < int(values.size()))
            {
                values.erase(values.begin() + column_);
            }
        };
        erase(table.titles);
        erase(table.widths);
        erase(table.groups);
        for (auto& cells : table.rows)
        {
            erase(cells);
        }
        column_ = std::min(column_, int(table.titles.size()) - 1);
    }
    else if (command == L"addRow")
    {
        table.rows.emplace_back(table.titles.size());
        table.rows.back().front() = L"记录" + std::to_wstring(table.rows.size());
        row_ = int(table.rows.size()) - 1;
        int lines = int(table.rows.size()) + (table.groups.empty() ? 1 : 2);
        item.rect.h = std::min(32767, std::max(item.rect.h, lines * preview_[Active()]->theme.row + 2));
    }
    else if (command == L"removeRow")
    {
        if (row_ < 0 || row_ >= int(table.rows.size()))
        {
            return Status(L"先在画布上单击要删除的数据行。");
        }
        table.rows.erase(table.rows.begin() + row_);
        row_ = std::min(row_, int(table.rows.size()) - 1);
    }
    table.Store(item);
    Save();
    *Current() = std::move(item);
    Update(true);
    Status(L"表格已更新。双击表头改列名，双击单元格修改内容，右侧列宽支持用 | 分隔。");
}

void WSDesigner::CellAt(const Item& item, NimRect rect, int x, int y)
{
    Table table(item);
    const int h = preview_[Active()]->theme.row;
    const bool header = Value(item, L"showheader") == L"true";
    row_ = (y - rect.y) / h - (header ? table.groups.empty() ? 1 : 2 : 0);
    int edge = rect.x;
    for (int j = 0; j < int(table.titles.size()); ++j)
    {
        edge += table.Width(j, rect.w);
        if (x < edge)
        {
            column_ = j;
            break;
        }
    }
    Describe(true);
}

// 直接在文字、表头和数据格上编辑，与右侧面板共用属性提交和撤销路径。
void WSDesigner::BeginInline(NimRect rect)
{
    const auto* item = Current();
    if (!item)
    {
        return;
    }
    std::wstring value;
    inline_ = {};
    inline_.index = Active();
    if (IsTable(item->tag))
    {
        Table table(*item);
        if (column_ < 0 || column_ >= int(table.titles.size()) || row_ < -1 || row_ >= int(table.rows.size()))
        {
            return;
        }
        inline_.column = column_;
        inline_.row = row_;
        int width = rect.w;
        for (int j = 0; j < column_; ++j)
        {
            rect.x += table.Width(j, width);
        }
        rect.w = table.Width(column_, width);
        rect.h = preview_[Active()]->theme.row;
        rect.y += (row_ + (Value(*item, L"showheader") == L"true" ? table.groups.empty() ? 1 : 2 : 0)) * rect.h;
        value = row_ < 0 ? table.titles[column_] : table.rows[row_][column_];
        inline_.field = row_ < 0 ? L"items" : L"rows";
    }
    else
    {
        const auto fields = Split(Definition(item->tag).fields, L',');
        inline_.field = L"text";
        if (std::find(fields.begin(), fields.end(), L"text") == fields.end())
        {
            for (auto key :
                 {L"items", L"data", L"value", L"placeholder", L"icon", L"lower", L"tasks", L"nodes"})
            {
                if (std::find(fields.begin(), fields.end(), key) != fields.end())
                {
                    inline_.field = key;
                    break;
                }
            }
            if (inline_.field == L"text")
            {
                return Status(L"请在右侧修改该控件的专用属性。");
            }
        }
        value = Value(*item, inline_.field);
        rect.h = std::max(32, std::min(42, rect.h));
        rect.w = std::max(142, rect.w);
    }
    inline_.rect = rect;
    auto edit = inline_.control = std::make_shared<WSClearEdit>();
    edit->Configure({{L"text", value}, {L"maxlength", L"65536"}});
    edit->Arrange(rect, 0);
    edit->copy = Get(L"design")->copy;
    edit->Input({WSInput::Type::Key, 0, 0, 0, WSInput::Key::SelectAll});
    Status(L"正在编辑   " + Caption(inline_.field) + L"    回车确认，Esc 取消。");
}

bool WSDesigner::FinishInline(bool commit)
{
    if (!inline_.control)
    {
        return true;
    }
    auto editor = std::move(inline_);
    inline_ = {};
    Get(L"design")->Refresh();
    if (!commit || editor.index != Active() || !Current())
    {
        return true;
    }
    auto value = editor.control->text;
    if (editor.column >= 0)
    {
        if (value.find_first_of(L"|;\r\n") != std::wstring::npos || (editor.row < 0 && value.empty()))
        {
            Status(L"列名不能为空，单元格内容不能包含 |、分号或换行。");
            return false;
        }
        Table table(*Current());
        auto& line = editor.row < 0 ? table.titles : table.rows[editor.row];
        line[editor.column] = value;
        Item item = *Current();
        table.Store(item);
        value = Value(item, editor.field);
    }
    return Apply(editor.field, value);
}

bool WSDesigner::InlineInput(const WSInput& e)
{
    if (!inline_.control)
    {
        return false;
    }
    if (e.type == WSInput::Type::Blur || e.type == WSInput::Type::Cancel || e.key == WSInput::Key::Enter ||
        e.key == WSInput::Key::Escape || (e.Click() && !inline_.rect.Has(e.x, e.y)))
    {
        FinishInline(e.key != WSInput::Key::Escape && e.type != WSInput::Type::Cancel);
        return !e.Click();
    }
    inline_.control->Input(e);
    return true;
}

std::wstring WSDesigner::ColumnField(const std::wstring& key) const
{
    const auto& item = page_.items[Active()];
    if (key == L"track" && UsesTracks(Active()))
    {
        return TrackValue(Active());
    }
    if (!IsTable(item.tag) || (key != L"columnname" && key != L"columnwidth"))
    {
        return Value(item, key);
    }
    Table table(item);
    if (column_ < 0 || column_ >= int(table.titles.size()))
    {
        return {};
    }
    return key == L"columnname" ? table.titles[column_] : std::to_wstring(table.Width(column_, item.rect.w));
}

bool WSDesigner::EditColumn(const std::wstring& key, const std::wstring& value)
{
    auto& item = *Current();
    Table table(item);
    if (column_ < 0 || column_ >= int(table.titles.size()))
    {
        return false;
    }
    if (key == L"columnname")
    {
        if (value.empty() || value.find_first_of(L"|;\r\n") != std::wstring::npos)
        {
            Status(L"请输入不含分隔符的列名。");
            return false;
        }
        table.titles[column_] = value;
        return Apply(L"items", Join(table.titles, L'|'));
    }
    if (Integer(value, 0) < 36 || Integer(value, 0) > 2000)
    {
        Status(L"列宽应为 36 至 2000 的整数。");
        return false;
    }
    while (table.widths.size() < table.titles.size())
    {
        table.widths.push_back(std::to_wstring(table.Width(int(table.widths.size()), item.rect.w)));
    }
    table.widths[column_] = value;
    return Apply(L"widths", Join(table.widths, L'|'));
}
