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
    auto propertyInfo = WSMetadata::Property(item.tag, key);
    return propertyInfo ? propertyInfo->defaultValue : WSMetadata::Default(item.tag, key);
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
            if (auto* item = Current(); item && !item->missing && !pageSelected_ && e.action == L"command")
            {
                if (auto edit = WSPropertyEditorFactory::Find(item->tag, name))
                {
                    auto before = Active();
                    auto object = item->props.at(L"name");
                    value = Value(*item, name);
                    if (!edit(value) || Active() != before || !Current() ||
                        Current()->props.at(L"name") != object)
                    {
                        return;
                    }
                }
            }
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
            Get(L"apply")->Set(L"text", L"应用属性");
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
    auto custom = valid && item && !pageSelected_ && WSPropertyEditorFactory::Find(item->tag, key);
    Get(L"apply")->Set(L"text", custom ? L"打开属性编辑器" : L"应用属性");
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
        auto minimum = std::to_wstring(int(std::clamp(editor.minimum, -100000000., 100000000.)));
        auto maximum = std::to_wstring(int(std::clamp(editor.maximum, -100000000., 100000000.)));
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
        auto info = WSMetadata::Property(pageSelected_ ? L"WSCanvasEditor" : item->tag, key);
        if (info && info->description != info->label)
        {
            hint = L"    " + info->description;
        }
        if (key == L"track")
        {
            hint = L"    80 固定尺寸，* 自动伸缩，2* 分配双倍空间。";
        }
        if (editor.type == WSItemDelegate::Kind::Color || editor.type == WSItemDelegate::Kind::ColorList)
        {
            hint = L"    点击色块选色，点击文字输入 #RRGGBB 或 #AARRGGBB，多色用 | 分隔。";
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
        keys = {L"layout",       L"gap",   L"inset",      L"columns",    L"tracks", L"windowwidth",
                L"windowheight", L"index", L"labelwidth", L"flowheight", L"basis"};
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
        const auto& info = Definition(item->tag);
        for (const auto& key : Split(info.fields, L','))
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
        for (auto key : {L"enabled", L"visible", L"theme", L"density", L"tabstop"})
        {
            add(key);
        }
        const auto& parentProps = item->parent < 0 ? page_.canvas : page_.items[item->parent].props;
        if (Automatic(parentProps))
        {
            auto mode = parentProps.at(L"layout");
            for (auto key : {L"layoutwidth", L"layoutheight", L"minwidth", L"minheight", L"maxwidth",
                             L"maxheight", L"alignx", L"aligny"})
            {
                add(key);
            }
            if (mode == L"grid")
            {
                add(L"colspan");
                add(L"rowspan");
            }
            if (mode == L"anchor")
            {
                add(L"anchors");
            }
            if (mode == L"horizontal" || mode == L"vertical")
            {
                add(L"spacebefore");
                add(L"spaceafter");
            }
        }
        if (WSMetadata::Find(item->tag))
        {
            for (auto key : {L"accessibleName", L"accessibleDescription", L"accessibleRole",
                             L"accessibleHidden", L"accessibleUnit", L"accessibleLabelledBy"})
            {
                add(key);
            }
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
        if (item && !WSRegistry::Source(item->tag).empty())
        {
            if (const auto* field = WSMetadata::Property(item->tag, key))
            {
                title = field->label;
            }
        }
        if (key.rfind(L"accessible", 0) == 0)
        {
            title = L"无障碍 · " + title;
        }
        if (key == L"track" && item)
        {
            title = L"布局尺寸";
        }
        if (key == L"columns" && (pageSelected_ || (item && item->tag == L"WSCanvasEditor")))
        {
            title = L"网格列数";
        }
        rows.push_back({title, pageSelected_ ? PageValue(key) : ColumnField(key)});
        auto editor = Delegate(key, pageSelected_ ? L"WSCanvasEditor" : item->tag);
        if (item && item->missing)
        {
            editor.type = WSItemDelegate::Kind::ReadOnly;
        }
        grid->SetRowDelegate(i, editor);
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
    if (current && current->missing)
    {
        return reject(L"插件未加载，保留原始控件内容。");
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
    auto old = Value(*current, key);
    if (value == old)
    {
        return true;
    }
    auto item = *current;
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
        std::wstring reason;
        if (!WSMetadata::Validate(item.tag, key, value, &reason))
        {
            return reject(reason);
        }
        if (IsTable(item.tag) && key == L"items" && value.empty())
        {
            return reject(L"表格至少保留一列。");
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
    if (item.tag == L"WSCanvasEditor" && key == L"layout" && value == L"anchor")
    {
        if (Automatic(current->props))
        {
            SnapshotPositions(Active());
        }
        auto box = rectangles_[Active()];
        item.props[L"basis"] = std::to_wstring(std::max(1, box.w)) + L"," + std::to_wstring(std::max(1, box.h));
        item.props[L"inset"] = L"0";
    }
    if (item.tag == L"WSCanvasEditor" && key == L"layout" && value == L"free" && Automatic(current->props))
    {
        SnapshotPositions(Active());
    }
    *current = std::move(item);
    Update(true);
    Status(L"已更新   " + Caption(key) + L"    " + key);
    return true;
}
