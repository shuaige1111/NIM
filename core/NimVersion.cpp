#include "core/NimVersion.h"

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
