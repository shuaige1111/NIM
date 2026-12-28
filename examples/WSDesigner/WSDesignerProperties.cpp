#include "WSDesigner.h"
#include <sstream>

std::wstring WSDesigner::Value(const Item& item, const std::wstring& key)
{
    if (key == L"x" || key == L"y" || key == L"width" || key == L"height")
    {
        auto r = item.rect;
        return std::to_wstring(key == L"x" ? r.x : key == L"y" ? r.y : key == L"width" ? r.w : r.h);
    }
    auto property = item.props.find(key);
    if (property != item.props.end())
    {
        return property->second;
    }
    if (item.tag == L"WSCanvasEditor")
    {
        if (key == L"layout")
        {
            return L"free";
        }
        if (key == L"columns" || key == L"gap" || key == L"inset")
        {
            return key == L"columns" ? L"2" : key == L"gap" ? L"8" : L"0";
        }
    }
    if (key == L"buttonlayout" && item.tag == L"WSSpinBox")
    {
        return L"sides";
    }
    if (key == L"linewidth" && item.tag == L"WSChart")
    {
        return L"2";
    }
    if (key == L"weight" && item.tag == L"WSIcon")
    {
        return L"0";
    }
    if (Delegate(key, item.tag).type == WSItemDelegate::Kind::Check)
    {
        static const std::set<std::wstring> enabled = {
            L"enabled",  L"visible",    L"showvalue", L"legend",   L"zoom",         L"active",     L"expanded",
            L"showtabs", L"showheader", L"linked",    L"rowlines", L"doublelayout", L"collapsible"};
        bool checked = enabled.count(key) || (key == L"editable" && item.tag == L"WSPropertyGrid");
        return checked && !(item.tag == L"WSDrawer" && key == L"expanded") ? L"true" : L"false";
    }
    return {};
}

void WSDesigner::BindProperties()
{
    Get<WSRenderView>(L"propertyTitle")->render = [this](NimCanvas& p, NimRect r)
    {
        const auto item = Current();
        auto t = WSThemeManager::Current();
        p.Fill(r, t.surface);
        p.Text(r,
               item            ? Definition(item->tag).label + L"    " + item->tag
               : pageSelected_ ? L"窗口与整页布局"
                               : L"对象属性",
               t.ink, 15, 0, true);
    };
    auto grid = Get<WSPropertyGrid>(L"properties");
    grid->changed = [this](const WSChange& event)
    {
        if (event.action == L"invalid")
        {
            return Status(L"输入格式无效，请检查数字、颜色或选项。");
        }
        if (event.index < 0 || event.index >= int(fields_.size()) || (!Current() && !pageSelected_) ||
            mode_ != 0)
        {
            return;
        }
        if (event.action == L"select")
        {
            ShowField(event.index);
        }
        else if (event.action == L"edit")
        {
            auto key = fields_[event.index];
            if (!Apply(key, event.value))
            {
                Describe();
            }
            ShowField(event.index);
        }
    };
    auto apply = [this](const WSChange& e)
    {
        if (e.action == L"command" || e.action == L"commit")
        {
            auto name = Get(L"attribute")->text;
            auto value = Get(L"content")->text;
            Apply(name, value);
        }
    };
    Get(L"apply")->changed = apply;
    Get(L"content")->changed = apply;
    Get(L"attribute")->changed = [this](const WSChange& e)
    {
        if (e.action == L"input")
        {
            detailRow_ = -1;
            Get<WSMdiArea>(L"detail")->Reopen(0);
        }
    };
    Get(L"number")->changed = [this](const WSChange& e)
    {
        if (e.action == L"invalid")
        {
            Status(L"请输入有效数字。");
        }
        if (e.action == L"commit" && detailRow_ >= 0 && detailRow_ < int(fields_.size()))
        {
            auto key = fields_[detailRow_];
            if (!Apply(key, e.value))
            {
                ShowField(detailRow_);
            }
        }
    };
}

void WSDesigner::ShowField(int row)
{
    detailRow_ = row;
    auto* item = Current();
    bool valid = (item || pageSelected_) && row >= 0 && row < int(fields_.size());
    const std::wstring key = valid ? fields_[row] : L"";
    Get(L"attribute")->Set(L"text", key);
    auto value = valid ? (pageSelected_ ? PageValue(key) : ColumnField(key)) : L"";
    Get(L"content")->Set(L"text", value);
    auto editor = valid ? Delegate(key, pageSelected_ ? L"WSCanvasEditor" : item->tag) : WSItemDelegate{};
    auto numeric = editor.type == WSItemDelegate::Kind::Number && editor.integral;
    Get<WSMdiArea>(L"detail")->Reopen(numeric ? 1 : 0);
    if (numeric)
    {
        // 明细区选用右侧箭头。仅在数值或量程变化时同步，避免长按被回写打断。
        auto spin = Get<WSSpinBox>(L"number");
        int current = Integer(value, int(editor.initial));
        auto minimum = std::to_wstring(int(editor.minimum));
        auto maximum = std::to_wstring(int(editor.maximum));
        if (spin->Get(L"min") != minimum || spin->Get(L"max") != maximum)
        {
            spin->Configure({{L"buttonlayout", L"right"},
                             {L"min", minimum},
                             {L"max", maximum},
                             {L"value", std::to_wstring(current)}});
        }
        else if (spin->Value() != current)
        {
            spin->SetValue(current);
        }
    }
    if (valid)
    {
        std::wstring hint;
        if (key == L"items" || key == L"widths" || key == L"headers")
        {
            hint = L"    用 | 分隔各项";
        }
        if (key == L"track")
        {
            hint = L"    填 80 固定为 80 像素，填 * 自动伸缩，填 2* 分配双倍空间。";
        }
        if (key == L"tracks")
        {
            hint = L"    横向或纵向尺寸用 | 分隔，48 表示固定 48 像素，* 和 2* 按 1:2 分配剩余空间。";
        }
        if (key == L"rows")
        {
            hint = L"    单元格用 | 分隔，行用 ; 分隔";
        }
        if (editor.type == WSItemDelegate::Kind::Color || editor.type == WSItemDelegate::Kind::ColorList)
        {
            hint = L"    点击色块选色，点击文字可输入 #RRGGBB 或 #AARRGGBB，多色用 | 分隔。";
        }
        if (key == L"buttonlayout")
        {
            hint = L"    sides 左右减加按钮    right 右侧上下箭头";
        }
        if (key == L"weight")
        {
            hint = L"    0 表示自动线宽，右侧上下箭头每次调整 1。";
        }
        Status(Caption(key) + L"    " + key + hint);
    }
}

// 切换控件时先清理旧委托，普通修改只回填数值，保留表格滚动位置和正在编辑的下一项。
void WSDesigner::Describe(bool keep)
{
    auto grid = Get<WSPropertyGrid>(L"properties");
    auto* item = Current();
    Get(L"propertyTitle")->Refresh();
    Get(L"cellInfo")->Refresh();
    Get<WSMdiArea>(L"tools")->Reopen(mode_ == 0 && item && IsTable(item->tag) ? 1 : 0);
    std::vector<std::wstring> keys;
    if (pageSelected_ && mode_ == 0)
    {
        keys = {L"layout", L"gap", L"inset", L"columns", L"tracks", L"windowwidth", L"windowheight"};
    }
    else if (item && mode_ == 0)
    {
        auto add = [&](const std::wstring& key)
        {
            if (!key.empty() && std::find(keys.begin(), keys.end(), key) == keys.end())
            {
                keys.push_back(key);
            }
        };
        add(L"name");
        if (IsTable(item->tag))
        {
            add(L"items");
            add(L"columnname");
            add(L"columnwidth");
        }
        for (const auto& key : Split(Definition(item->tag).fields, L','))
        {
            add(key);
        }
        if (UsesTracks(Active()))
        {
            add(L"track");
        }
        add(L"accent");
        if (!Managed(Active()))
        {
            add(L"x");
            add(L"y");
            add(L"width");
            add(L"height");
        }
        for (auto key : {L"enabled", L"visible", L"theme", L"density"})
        {
            add(key);
        }
        for (const auto& pair : item->props)
        {
            add(pair.first);
        }
    }
    if (keep && keys == fields_ && (item || pageSelected_))
    {
        for (int i = 0; i < int(keys.size()); ++i)
        {
            grid->UpdateCell(i, 1, pageSelected_ ? PageValue(keys[i]) : ColumnField(keys[i]));
        }
        ShowField(detailRow_);
        return;
    }
    fields_ = std::move(keys);
    grid->ClearRowDelegates();
    std::vector<WSTable::WSRow> rows;
    for (int i = 0; i < int(fields_.size()); ++i)
    {
        auto& key = fields_[i];
        auto title = key == L"items" && item && IsTable(item->tag) ? L"列名" : Caption(key);
        if (key == L"track" && item)
        {
            title = L"布局尺寸";
        }
        if (key == L"columns" && (pageSelected_ || (item && item->tag == L"WSCanvasEditor")))
        {
            title = L"网格列数";
        }
        rows.push_back({title, pageSelected_ ? PageValue(key) : ColumnField(key)});
        grid->SetRowDelegate(i, Delegate(key, pageSelected_ ? L"WSCanvasEditor" : item->tag));
    }
    grid->SetRows(std::move(rows));
    ShowField(-1);
}

bool WSDesigner::Apply(const std::wstring& key, const std::wstring& value)
{
    auto* current = Current();
    auto reject = [this](const std::wstring& reason)
    {
        Status(reason);
        return false;
    };
    if (pageSelected_ && mode_ == 0)
    {
        return ApplyPage(key, value);
    }
    if (mode_ != 0 || !current || !Name(key))
    {
        return reject(L"请在设计模式选中控件并填写属性名。");
    }
    if (key == L"name" && (!Name(value) || std::any_of(page_.items.begin(), page_.items.end(),
                                                       [&](const Item& other)
                                                       {
                                                           return &other != current &&
                                                                  other.props.at(L"name") == value;
                                                       })))
    {
        return reject(L"对象名无效或已存在。");
    }
    if (key == L"track" && UsesTracks(Active()))
    {
        return SetTrack(Active(), value);
    }
    if (IsTable(current->tag) && (key == L"columnname" || key == L"columnwidth"))
    {
        return EditColumn(key, value);
    }
    if (key == L"columns" && current->tag == L"WSCanvasEditor" && Integer(value, 0) > 256)
    {
        return reject(L"网格列数应为 1 至 256。");
    }
    if (key == L"tracks" && !ValidTracks(value))
    {
        return reject(L"尺寸请使用 48|*|2* 这样的格式。");
    }
    auto old = Value(*current, key);
    if (value == old)
    {
        return true;
    }
    auto item = *current;
    auto editor = Delegate(key, item.tag);
    using Kind = WSItemDelegate::Kind;
    if (key == L"x" || key == L"y" || key == L"width" || key == L"height")
    {
        auto number = Integer(value, -1);
        bool size = key == L"width" || key == L"height";
        if (number < int(size) || number > 32767)
        {
            return reject(L"坐标应为非负整数，宽高应为正整数，最大值为 32767。");
        }
        auto& r = item.rect;
        auto& target = key == L"x" ? r.x : key == L"y" ? r.y : key == L"width" ? r.w : r.h;
        target = number;
        if (item.props.count(key) || (item.parent >= 0 && IsLayout(page_.items[item.parent].tag)))
        {
            item.props[key] = value;
        }
    }
    else
    {
        if (editor.type == Kind::Number && !value.empty())
        {
            std::wistringstream stream(value);
            stream.imbue(std::locale::classic());
            double v = 0;
            if (!(stream >> v) || !stream.eof() || !std::isfinite(v) || v < editor.minimum ||
                v > editor.maximum || (editor.integral && std::floor(v) != v))
            {
                return reject(L"请输入有效数字。");
            }
        }
        if (editor.type == Kind::Check && !value.empty() && value != L"true" && value != L"false" &&
            value != L"0" && value != L"1")
        {
            return reject(L"布尔值应为 true 或 false。");
        }
        if (editor.type == Kind::Choice && !value.empty() &&
            std::find(editor.choices.begin(), editor.choices.end(), value) == editor.choices.end())
        {
            return reject(L"请从该属性的候选项中选择。");
        }
        if ((editor.type == Kind::Color || editor.type == Kind::ColorList) && !value.empty() &&
            !WSColor::Valid(value, editor.type == Kind::ColorList))
        {
            return reject(L"颜色支持 #RRGGBB 或 #AARRGGBB，多色用 | 分隔。");
        }
        if (IsTable(item.tag) && key == L"items" && value.empty())
        {
            return reject(L"表格至少保留一列。");
        }
        if (key == L"widths" && !value.empty() && IsTable(item.tag))
        {
            for (const auto& width : Split(value, L'|'))
            {
                if (Integer(width, 0) < 36 || Integer(width, 0) > 2000)
                {
                    return reject(L"列宽为 36 至 2000 的整数，用 | 分隔。");
                }
            }
        }
        if (value.empty())
        {
            item.props.erase(key);
        }
        else
        {
            item.props[key] = value;
        }
        if (IsTable(item.tag) && key == L"items")
        {
            Table table(item);
            column_ = std::clamp(column_, 0, std::max(0, int(table.titles.size()) - 1));
            table.Store(item);
        }
    }
    Save();
    if (item.tag == L"WSCanvasEditor" && key == L"layout" && value == L"free" && Automatic(current->props))
    {
        SnapshotPositions(Active());
    }
    *current = std::move(item);
    Update(true);
    Status(L"已更新   " + Caption(key) + L"    " + key);
    return true;
}
