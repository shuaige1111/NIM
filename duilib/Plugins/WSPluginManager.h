#pragma once
#include "duilib/Widgets/WSRegistry.h"
#include <filesystem>

struct WSPluginInfo
{
    std::filesystem::path manifest, library;
    std::string id, name, version, minimumNimVersion;
    uint32_t pluginApi = 0;
    bool designer = false, loaded = false;
    std::vector<std::wstring> controls;
    std::string diagnostic;
};

class WS_UI_API WSPluginManager final
{
  public:
    static std::vector<WSPluginInfo> Discover(const std::filesystem::path& directory);
    static WSPluginInfo Inspect(const std::filesystem::path& manifest);
    // 仅宿主可以授权完整清单路径，不从布局读取任何加载路径。
    static bool Trust(const std::filesystem::path& manifest);
    static WSPluginInfo Load(const std::filesystem::path& manifest, bool designer = false);
    static std::vector<WSPluginInfo> LoadConfigured(bool designer = false);
    static std::vector<WSPluginInfo> Loaded();
    static std::vector<uint8_t> Resource(const std::string& id, const std::string& key);
    static bool Unload(const std::string& id);
};
