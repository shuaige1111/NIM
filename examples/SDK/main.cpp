#include <core/NimVersion.h>
#include <iostream>

int main()
{
    if (!NimVersion::Compatible())
    {
        std::cerr << "NIM header and runtime versions are incompatible.\n";
        return 1;
    }
    const auto& build = NimVersion::Build();
    std::cout << build.system << "-" << build.architecture << " " << build.configuration << " | "
              << build.compiler << '\n';
    std::cout << "NIM " << NimVersion::Runtime() << " | ABI " << NimVersion::Abi() << '\n';
    return 0;
}
