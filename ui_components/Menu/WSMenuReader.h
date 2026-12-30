#pragma once
#include "ui_components/WSDesktop.h"

class WSMenuReader final
{
  public:
    using Attributes = std::map<std::wstring, std::wstring>;
    bool Parse(const std::wstring& xml);
    bool Begin(const std::wstring& name, Attributes fields)
    {
        if (stack_.empty())
        {
            if (name != L"Menu" || seen_)
            {
                return false;
            }
            stack_.push_back(&root);
            seen_ = true;
            return true;
        }
        if (stack_.size() > 16 || ++count_ > 4096 || (name != L"Item" && name != L"Separator"))
        {
            return false;
        }
        auto& items = *stack_.back();
        items.push_back({fields[L"id"], fields[L"text"], fields[L"icon"], fields[L"shortcut"],
                         fields[L"checked"] == L"true", fields[L"enabled"] != L"false", name == L"Separator"});
        stack_.push_back(&items.back().children);
        return true;
    }
    bool End()
    {
        if (stack_.empty())
        {
            return false;
        }
        stack_.pop_back();
        return true;
    }
    bool Complete() const
    {
        return stack_.empty() && !root.empty();
    }
    std::vector<WSMenuItem> root;

  private:
    std::vector<std::vector<WSMenuItem>*> stack_;
    bool seen_ = false;
    int count_ = 0;
};
