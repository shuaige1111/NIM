#pragma once
#include <cstdint>

#define NIM_DEPRECATED(message) [[deprecated(message)]]

// 版本描述由所属动态库持有，不跨模块分配字符串或传递 STL 对象。
struct NimBuildInfo
{
    enum Feature : uint32_t
    {
        UI = 1,
        Skia = 2
    };
    uint32_t size, abi, minor, patch, features;
    const char* system;
    const char* architecture;
    const char* configuration;
    const char* compiler;
};

#ifdef _WIN32
#define NIM_INFO_PUBLIC __declspec(dllexport)
#define NIM_INFO_IMPORT __declspec(dllimport)
#else
#define NIM_INFO_PUBLIC __attribute__((visibility("default")))
#define NIM_INFO_IMPORT NIM_INFO_PUBLIC
#endif

class NimCoreBuild final
{
  public:
#ifdef NimCore_EXPORTS
    NIM_INFO_PUBLIC
#else
    NIM_INFO_IMPORT
#endif
    static const NimBuildInfo& Info() noexcept;
};

class NimBaseBuild final
{
  public:
#ifdef NimBase_EXPORTS
    NIM_INFO_PUBLIC
#else
    NIM_INFO_IMPORT
#endif
    static const NimBuildInfo& Info() noexcept;
};

class NimDuiBuild final
{
  public:
#ifdef NimDui_EXPORTS
    NIM_INFO_PUBLIC
#else
    NIM_INFO_IMPORT
#endif
    static const NimBuildInfo& Info() noexcept;
};

class NimSkiaBuild final
{
  public:
#ifdef NimSkia_EXPORTS
    NIM_INFO_PUBLIC
#else
    NIM_INFO_IMPORT
#endif
    static const NimBuildInfo& Info() noexcept;
};

class NimComponentsBuild final
{
  public:
#ifdef NimComponents_EXPORTS
    NIM_INFO_PUBLIC
#else
    NIM_INFO_IMPORT
#endif
    static const NimBuildInfo& Info() noexcept;
};

class NimCEFBuild final
{
  public:
#ifdef NimCEF_EXPORTS
    NIM_INFO_PUBLIC
#else
    NIM_INFO_IMPORT
#endif
    static const NimBuildInfo& Info() noexcept;
};
#undef NIM_INFO_PUBLIC
#undef NIM_INFO_IMPORT
