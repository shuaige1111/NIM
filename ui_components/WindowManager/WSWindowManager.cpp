#include "ui_components/WSDesktop.h"

class WSWindowRegistry final
{
  public:
    using Key = std::pair<std::wstring, std::wstring>;
    struct Entry
    {
        uintptr_t handle;
        size_t serial;
    };
    std::map<Key, Entry> entries;
    size_t serial = 0;
    bool allow = true;
    static WSWindowRegistry& Current()
    {
        thread_local WSWindowRegistry state;
        return state;
    }
};

bool WSWindowManager::Register(const std::wstring& group, const std::wstring& id, WSWindow& window)
{
    auto& state = WSWindowRegistry::Current();
    if (!state.allow || group.empty() || id.empty() || !window.IsOpen() || !window.Dispatcher().IsUiThread() ||
        Find(group, id))
    {
        return false;
    }
    auto key = std::make_pair(group, id);
    auto serial = ++state.serial;
    state.entries[key] = {window.Handle(), serial};
    // 旧窗口延迟销毁时，同名的新窗口可能已登记。
    window.OnClosed(
        [key, serial]
        {
            auto& entries = WSWindowRegistry::Current().entries;
            auto it = entries.find(key);
            if (it != entries.end() && it->second.serial == serial)
            {
                entries.erase(it);
            }
        });
    return true;
}

void WSWindowManager::AllowRegistration(bool allow)
{
    WSWindowRegistry::Current().allow = allow;
}

void WSWindowManager::Unregister(const std::wstring& group, const std::wstring& id)
{
    WSWindowRegistry::Current().entries.erase({group, id});
}

WSWindow* WSWindowManager::Find(const std::wstring& group, const std::wstring& id)
{
    auto& entries = WSWindowRegistry::Current().entries;
    auto found = entries.find({group, id});
    return found == entries.end() ? nullptr : WSWindow::FromHandle(found->second.handle);
}

std::vector<WSWindow*> WSWindowManager::All(const std::wstring& group)
{
    std::vector<WSWindow*> result;
    for (const auto& pair : WSWindowRegistry::Current().entries)
    {
        if (group.empty() || group == pair.first.first)
        {
            if (auto window = WSWindow::FromHandle(pair.second.handle))
            {
                result.push_back(window);
            }
        }
    }
    return result;
}

WSWindow* WSWindowManager::ShowOnce(WSWindow& parent, const std::wstring& group, const std::wstring& id,
                                    const std::wstring& layout, const std::wstring& title,
                                    WSWindow::Ready ready)
{
    if (auto current = Find(group, id))
    {
        current->Activate();
        return current;
    }
    if (group.empty() || id.empty() || !WSWindowRegistry::Current().allow)
    {
        return nullptr;
    }
    auto window = parent.Open(layout, title,
                              [&](WSWindow& child)
                              {
                                  if (!Register(group, id, child))
                                  {
                                      child.Close();
                                      return;
                                  }
                                  if (ready)
                                  {
                                      ready(child);
                                  }
                              });
    return window && window->IsOpen() ? window.get() : nullptr;
}

void WSWindowManager::CloseAll(const std::wstring& group)
{
    auto windows = All(group);
    for (auto window : windows)
    {
        window->Close();
    }
}
