#include "core/NimVersion.h"
#include <string_view>

// 参数的默认值来自调用方头文件，实际版本由当前加载的动态库给出。
const char* NimVersion::Runtime() noexcept
{
    return NIM_VERSION_STRING;
}

unsigned NimVersion::Abi() noexcept
{
    return NIM_ABI_VERSION;
}

bool NimVersion::Compatible(unsigned abi, unsigned minor) noexcept
{
    return abi == NIM_ABI_VERSION && minor <= NIM_VERSION_MINOR;
}

const NimBuildInfo& NimVersion::Build() noexcept
{
    return NimCoreBuild::Info();
}

bool NimVersion::Matches(const NimBuildInfo& other) noexcept
{
    const auto& core = Build();
    return core.size == other.size && other.system && other.compiler && other.architecture &&
           other.configuration && core.abi == other.abi && core.minor == other.minor &&
           core.patch == other.patch && core.features == other.features &&
           std::string_view(core.system) == other.system &&
           std::string_view(core.architecture) == other.architecture &&
           std::string_view(core.configuration) == other.configuration &&
           std::string_view(core.compiler) == other.compiler;
}
