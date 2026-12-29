#include "WSPluginInternal.h"
#include "core/NimLog.h"
#include <stdexcept>

class WSPluginStore final
{
  public:
    struct Module
    {
        WSPluginInfo info;
        WSPluginApiV1 api;
        void* handle;
    };
    std::map<std::filesystem::path, WSPluginInfo> trusted;
    std::map<std::string, Module> modules;
    bool initializing = false;
    static WSPluginStore& State()
    {
        static WSPluginStore instance;
        return instance;
    }
};

std::vector<WSPluginInfo> WSPluginManager::Discover(const std::filesystem::path& directory)
{
    std::vector<WSPluginInfo> result;
    std::error_code error;
    auto root = std::filesystem::absolute(directory, error);
    if (error)
    {
        return result;
    }
    std::filesystem::directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied,
                                           error);
    for (; !error && it != std::filesystem::directory_iterator(); it.increment(error))
    {
        std::error_code ec;
        if (!it->is_directory(ec) || it->is_symlink(ec))
        {
            continue;
        }
        auto file = it->path() / "plugin.json";
        if (std::filesystem::is_regular_file(file, ec))
        {
            result.push_back(Inspect(file));
        }
    }
    std::sort(result.begin(), result.end(),
              [](const auto& a, const auto& b)
              {
                  return a.manifest < b.manifest;
              });
    return result;
}

bool WSPluginManager::Trust(const std::filesystem::path& path)
{
    auto info = Inspect(path);
    if (!info.diagnostic.empty())
    {
        return false;
    }
    WSPluginStore::State().trusted[info.manifest] = info;
    return true;
}

WSPluginInfo WSPluginManager::Load(const std::filesystem::path& path, bool designer)
{
    auto info = Inspect(path);
    if (!info.diagnostic.empty())
    {
        return info;
    }
    auto& store = WSPluginStore::State();
    auto trust = store.trusted.find(info.manifest);
    if (trust == store.trusted.end() || trust->second.library != info.library || trust->second.id != info.id ||
        trust->second.version != info.version || trust->second.controls != info.controls)
    {
        info.diagnostic = "Plugin not explicitly trusted or manifest changed";
        return info;
    }
    if (designer && !info.designer)
    {
        info.diagnostic = "Plugin does not support the designer";
        return info;
    }
    auto found = store.modules.find(info.id);
    if (found != store.modules.end())
    {
        if (found->second.info.manifest == info.manifest)
        {
            return found->second.info;
        }
        info.diagnostic = "Duplicate plugin ID";
        return info;
    }
    if (store.initializing)
    {
        info.diagnostic = "Nested initialization denied";
        return info;
    }
    for (auto& tag : info.controls)
    {
        if (WSRegistry::Reserved(tag))
        {
            info.diagnostic = "Control name already registered: " + WSPluginRegistry::Utf8(tag);
            return info;
        }
    }
    store.initializing = true;
    void* module = nullptr;
    try
    {
        module = WSPluginLoader::Open(info.library, info.diagnostic);
        if (module)
        {
            auto entry = WSPluginLoader::Entry(module);
            WSPluginApiV1 api{};
            api.size = sizeof(api);
            api.version = NIM_PLUGIN_API;
            if (!entry || entry(&WSPluginRegistry::Host(), &api) != 1)
            {
                throw std::runtime_error("Plugin initializer missing or failed");
            }
            auto record = store.modules.emplace(info.id, WSPluginStore::Module{info, api, module});
            std::wstring reason;
            if (!WSPluginRegistry::Register(api, info, reason))
            {
                throw std::runtime_error(WSPluginRegistry::Utf8(reason));
            }
            record.first->second.info.loaded = true;
            info.loaded = true;
        }
    }
    catch (const std::exception& e)
    {
        info.diagnostic = e.what();
    }
    catch (...)
    {
        info.diagnostic = "Plugin raised an exception";
    }
    if (!info.loaded)
    {
        store.modules.erase(info.id);
        if (module)
        {
            WSPluginLoader::Close(module);
        }
    }
    store.initializing = false;
    return info;
}

std::vector<WSPluginInfo> WSPluginManager::LoadConfigured(bool designer)
{
    auto discovered = Discover(WSPluginLoader::Directory() / "plugins");
    for (const auto& path : WSPluginLoader::Configured())
    {
        auto info = Inspect(path);
        if (info.diagnostic.empty() && Trust(path))
        {
            info = Load(path, designer);
        }
        if (!info.diagnostic.empty())
        {
            NimLog::Warn(info.diagnostic);
        }
        auto entry = std::find_if(discovered.begin(), discovered.end(),
                                  [&](const auto& item)
                                  {
                                      return item.manifest == info.manifest;
                                  });
        if (entry == discovered.end())
        {
            discovered.push_back(info);
        }
        else
        {
            *entry = info;
        }
    }
    for (auto& info : discovered)
    {
        if (!info.loaded && info.diagnostic.empty())
        {
            info.diagnostic = "Not enabled";
        }
    }
    return discovered;
}

std::vector<WSPluginInfo> WSPluginManager::Loaded()
{
    std::vector<WSPluginInfo> result;
    for (const auto& entry : WSPluginStore::State().modules)
    {
        if (entry.second.info.loaded)
        {
            result.push_back(entry.second.info);
        }
    }
    return result;
}

bool WSPluginManager::Unload(const std::string&)
{
    // 已注册工厂和属性回调可能仍被使用，第一版统一在进程退出时回收。
    return false;
}

std::vector<uint8_t> WSPluginManager::Resource(const std::string& id, const std::string& key)
{
    auto& modules = WSPluginStore::State().modules;
    auto it = modules.find(id);
    if (it == modules.end() || !it->second.info.loaded || !it->second.api.resource)
    {
        return {};
    }
    const uint8_t* bytes = nullptr;
    uint32_t size = 0;
    try
    {
        if (it->second.api.resource(WSPluginRegistry::String(key), &bytes, &size) == 1 && bytes &&
            size <= 67108864)
        {
            return {bytes, bytes + size};
        }
    }
    catch (...)
    {
        NimLog::Warn("plugin.resource.failed");
    }
    return {};
}
