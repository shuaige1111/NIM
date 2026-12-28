#include "WSComponents.h"
#include <cwctype>
#include <limits>

void WSInputField::Load()
{
    WSEditor::Load();
}

bool WSInputField::Accept(const std::wstring& value, bool complete) const
{
    if (value.empty())
    {
        return !complete || !Flag(L"required");
    }
    if (tag == L"WSIPAddressEdit")
    {
        if (value.size() > 15 || value.front() == L'.' || value.find(L"..") != std::wstring::npos)
        {
            return false;
        }
        auto parts = Split(value, L'.');
        if (std::count(value.begin(), value.end(), L'.') > 3 ||
            (complete && (parts.size() != 4 || value.back() == L'.')))
        {
            return false;
        }
        for (const auto& part : parts)
        {
            if (part.size() > 3 || part.find_first_not_of(L"0123456789") != std::wstring::npos ||
                Parse(part, 256) > 255)
            {
                return false;
            }
        }
    }
    if (tag == L"WSMaskedEdit")
    {
        auto mask = Get(L"mask", L"###-####");
        if (value.size() > mask.size() || (complete && value.size() != mask.size()))
        {
            return false;
        }
        for (size_t i = 0; i < value.size(); ++i)
        {
            const bool valid = mask[i] == L'#'   ? std::iswdigit(value[i]) != 0
                               : mask[i] == L'A' ? std::iswalpha(value[i]) != 0
                                                 : mask[i] == value[i];
            if (!valid)
            {
                return false;
            }
        }
    }
    if (tag == L"WSUnitEdit")
    {
        const auto d = Parse(value, std::numeric_limits<double>::quiet_NaN());
        if (complete)
        {
            return std::isfinite(d) && d >= Number(L"min", -1e100) && d <= Number(L"max", 1e100);
        }
        return value.find_first_not_of(L"-+0123456789.eE") == std::wstring::npos;
    }
    return true;
}

bool WSInputField::Validate() const
{
    return Valid() && Accept(text, true);
}

void WSInputField::Draw(NimCanvas& p)
{
    auto original = bounds_;
    const bool choice = tag == L"WSTreeSelect" || tag == L"WSCascader" || tag == L"WSAutoComplete";
    const int extra = choice ? 28 : tag == L"WSUnitEdit" ? 54 : 0;
    bounds_.w = std::max(1, bounds_.w - extra);
    WSEditor::Draw(p);
    bounds_ = original;
    if (choice)
    {
        WSPainter::Icon(p, {bounds_.Right() - 22, bounds_.y + bounds_.h / 2 - 8, 16, 16}, L"chevron-down",
                        theme.muted);
    }
    else if (extra)
    {
        Label(p, {bounds_.Right() - extra, bounds_.y, extra, bounds_.h}, Get(L"unit"), theme.muted, 1);
    }
    if (!Validate() && !focused_)
    {
        p.Stroke(bounds_, theme.error);
    }
}

// 层级选项以斜杠分隔。级联模式每次只列出当前路径的下一层。
void WSInputField::Suggest(bool all)
{
    const bool cascade = tag == L"WSCascader";
    std::wstring prefix = cascade && !all ? text : L"";
    std::vector<std::wstring> options, values;
    for (const auto& item : items)
    {
        if (cascade)
        {
            if (item.rfind(prefix, 0) != 0)
            {
                continue;
            }
            auto end = item.find(L'/', prefix.size());
            const auto part = item.substr(prefix.size(), end - prefix.size());
            auto key = prefix + part + (end == std::wstring::npos ? L"" : L"/");
            if (std::find(values.begin(), values.end(), key) == values.end())
            {
                options.push_back(part + (end == std::wstring::npos ? L"" : L"    ›"));
                values.push_back(key);
            }
        }
        else if (all || text.empty() ||
                 std::search(item.begin(), item.end(), text.begin(), text.end(),
                             [](auto a, auto b)
                             {
                                 return std::towlower(a) == std::towlower(b);
                             }) != item.end())
        {
            values.push_back(item);
            auto depth = std::count(item.begin(), item.end(), L'/');
            options.push_back(tag == L"WSTreeSelect"
                                  ? std::wstring(depth * 3, L' ') + item.substr(item.find_last_of(L'/') + 1)
                                  : item);
        }
    }
    if (options.empty())
    {
        WSOverlay::Dismiss(window);
        return;
    }
    auto weak = std::weak_ptr<WSInputField>(std::static_pointer_cast<WSInputField>(shared_from_this()));
    WSOverlay::Show(shared_from_this(), std::move(options),
                    [weak, values, cascade](int i, const auto&)
                    {
                        if (auto field = weak.lock(); field && i >= 0)
                        {
                            field->text = values.at(i);
                            field->WSEditor::Load();
                            if (cascade && !field->text.empty() && field->text.back() == L'/')
                            {
                                field->Suggest(false);
                                return;
                            }
                            field->Publish({L"select", i, -1, field->text});
                            field->Refresh();
                        }
                    });
}

bool WSInputField::Handle(const WSInput& e)
{
    if (tag == L"WSHotkeyEdit" && e.type == WSType::Key && !e.text.empty())
    {
        text = std::wstring(e.ctrl ? L"Ctrl+" : L"") + (e.shift ? L"Shift+" : L"") +
               wchar_t(std::towupper(e.text.front()));
        Emit(L"commit", 0, text);
        return true;
    }
    if (tag == L"WSTreeSelect" || tag == L"WSCascader")
    {
        if (e.Click() || e.key == WSKey::Enter || e.key == WSKey::Down)
        {
            Suggest(true);
            return true;
        }
        return false;
    }
    if (tag == L"WSAutoComplete" && (e.key == WSKey::Down || (e.Click() && e.x >= bounds_.Right() - 28)))
    {
        Suggest(true);
        return true;
    }
    if (e.key == WSKey::Enter && !Validate())
    {
        Emit(L"invalid", -1, text);
        return true;
    }
    const auto old = text;
    auto count = PendingCount();
    const bool used = WSEditor::Handle(e);
    if (old != text)
    {
        if (!Accept(text, false))
        {
            text = old;
            DiscardPending(count);
            WSEditor::Load();
            Emit(L"invalid", -1, old);
        }
        else if (tag == L"WSAutoComplete")
        {
            Suggest(false);
        }
    }
    return used;
}

void WSForm::Field(const std::wstring& key, const std::shared_ptr<WSWidget>& input, Validator validator)
{
    fields_[key] = {input, std::move(validator)};
}

bool WSForm::Validate()
{
    errors_.clear();
    for (const auto& pair : fields_)
    {
        if (auto field = pair.second.first.lock())
        {
            auto editor = std::dynamic_pointer_cast<WSInputField>(field);
            auto basic = std::dynamic_pointer_cast<WSEditor>(field);
            auto message = pair.second.second ? pair.second.second(field->text) : L"";
            if (message.empty() && ((editor && !editor->Validate()) || (basic && !basic->Valid())))
            {
                message = L"输入格式不正确";
            }
            if (!message.empty())
            {
                errors_[pair.first] = message;
            }
        }
    }
    Publish({errors_.empty() ? L"submit" : L"invalid", int(errors_.size())});
    return errors_.empty();
}

const std::map<std::wstring, std::wstring>& WSForm::Errors() const
{
    return errors_;
}
