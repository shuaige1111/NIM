#include "duilib/Plugins/WSPluginInternal.h"
#define NOMINMAX
#include <windows.h>
#include <sstream>

std::filesystem::path WSPluginLoader::Directory()
{
    std::wstring path(32768, L'\0');
    DWORD n = ::GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (!n || n >= path.size())
    {
        return {};
    }
    path.resize(n);
    return std::filesystem::path(path).parent_path();
}

std::vector<std::filesystem::path> WSPluginLoader::Configured()
{
    std::vector<std::filesystem::path> paths;
    auto value = _wgetenv(L"NIM_TRUSTED_PLUGINS");
    if (value)
    {
        std::wistringstream input(value);
        for (std::wstring path; std::getline(input, path, L';');)
        {
            if (!path.empty())
            {
                paths.emplace_back(path);
            }
        }
    }
    return paths;
}

void* WSPluginLoader::Open(const std::filesystem::path& path, std::string& error)
{
    auto module = ::LoadLibraryExW(path.c_str(), nullptr,
                                   LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_APPLICATION_DIR |
                                       LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module)
    {
        error = "LoadLibraryEx failed: " + std::to_string(::GetLastError());
    }
    return module;
}

NimPluginInitializeFn WSPluginLoader::Entry(void* module)
{
    return reinterpret_cast<NimPluginInitializeFn>(
        ::GetProcAddress(static_cast<HMODULE>(module), "NimPluginInitialize"));
}

void WSPluginLoader::Close(void* module)
{
    ::FreeLibrary(static_cast<HMODULE>(module));
}
