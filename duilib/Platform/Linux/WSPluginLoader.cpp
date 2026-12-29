#include "duilib/Plugins/WSPluginInternal.h"
#include <cstdlib>
#include <dlfcn.h>
#include <sstream>

std::filesystem::path WSPluginLoader::Directory()
{
    std::error_code ec;
    return std::filesystem::read_symlink("/proc/self/exe", ec).parent_path();
}

std::vector<std::filesystem::path> WSPluginLoader::Configured()
{
    std::vector<std::filesystem::path> paths;
    auto value = std::getenv("NIM_TRUSTED_PLUGINS");
    if (value)
    {
        std::istringstream input(value);
        for (std::string path; std::getline(input, path, ':');)
        {
            if (!path.empty())
            {
                paths.emplace_back(std::filesystem::u8path(path));
            }
        }
    }
    return paths;
}

void* WSPluginLoader::Open(const std::filesystem::path& path, std::string& error)
{
    auto module = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!module)
    {
        auto* reason = dlerror();
        error = reason ? reason : "dlopen failed";
    }
    return module;
}

NimPluginInitializeFn WSPluginLoader::Entry(void* module)
{
    return reinterpret_cast<NimPluginInitializeFn>(dlsym(module, "NimPluginInitialize"));
}

void WSPluginLoader::Close(void* module)
{
    dlclose(module);
}
