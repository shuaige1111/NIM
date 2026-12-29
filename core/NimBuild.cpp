#include "core/NimVersion.h"

#define NIM_STR_IMPL(value) #value
#define NIM_STR(value) NIM_STR_IMPL(value)

const NimBuildInfo& NIM_BUILD_CLASS::Info() noexcept
{
#ifdef _WIN32
    constexpr auto system = "windows";
#else
    constexpr auto system = "linux";
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
    constexpr auto arch = "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
    constexpr auto arch = "x64";
#else
    constexpr auto arch = "other";
#endif
#ifdef _MSC_VER
    constexpr auto compiler = "MSVC " NIM_STR(_MSC_VER);
#elif defined(__clang__)
    constexpr auto compiler = "Clang " __clang_version__;
#else
    constexpr auto compiler = "GCC " __VERSION__;
#endif
    constexpr uint32_t features = 0
#ifdef NIM_FEATURE_UI
                                  | NimBuildInfo::UI
#endif
#ifdef NIM_FEATURE_SKIA
                                  | NimBuildInfo::Skia
#endif
        ;
    static constexpr NimBuildInfo info{
        sizeof(NimBuildInfo), NIM_ABI_VERSION, NIM_VERSION_MINOR, NIM_VERSION_PATCH, features, system, arch,
        NIM_BUILD_CONFIG,     compiler};
    return info;
}
