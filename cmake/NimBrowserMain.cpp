#include "ui_components/Browser/WSBrowser.h"

#ifdef _WIN32
#include <windows.h>

// CEF 官方启动器约定的导出入口。子进程在 Runtime 中退出，不会再次创建应用窗口。
extern "C" __declspec(dllexport) int RunWinMain(HINSTANCE, LPWSTR, int, void* sandbox, void*)
{
    return WSBrowserRuntime::Run(0, nullptr, WSBrowserApplication::Run, sandbox);
}

#else
int main(int argc, char** argv)
{
    return WSBrowserRuntime::Run(argc, argv, WSBrowserApplication::Run);
}

#endif
