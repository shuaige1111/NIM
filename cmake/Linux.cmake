# Linux 显式列出源文件，不编译原先的 Win32 消息泵、锁与线程。
add_library(NimBase SHARED base/framework/message_pump.cpp
    runtime/Dispatcher.cpp runtime/Worker.cpp runtime/linux/LinuxPump.cpp)
add_library(Nim::Base ALIAS NimBase)
target_compile_features(NimBase PUBLIC cxx_std_17)
target_include_directories(NimBase PUBLIC "$<BUILD_INTERFACE:${nim}>" "$<INSTALL_INTERFACE:include>")
target_link_libraries(NimBase PUBLIC Threads::Threads PRIVATE NimCore)
target_link_options(NimBase PRIVATE -Wl,-z,defs)

find_package(PkgConfig REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(LibXml2 REQUIRED)
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb)

add_library(NimDui SHARED
    ${ws_controls}
    duilib/Portable/Document.cpp
    duilib/Portable/Layout.cpp
    duilib/Portable/Controls.cpp
    duilib/Portable/Grid.cpp
    duilib/Portable/GridInput.cpp
    duilib/Portable/Editor.cpp
    duilib/Portable/Scene.cpp
    duilib/Platform/X11/X11Window.cpp
    duilib/Platform/X11/WSAppLinux.cpp
    duilib/Platform/X11/WSMonitors.cpp
    duilib/Platform/X11/Input.cpp
    duilib/Platform/X11/WSDrop.cpp
    duilib/Platform/Linux/Resources.cpp
    duilib/Platform/Linux/WSPluginLoader.cpp
    duilib/Platform/Linux/WSFileDialogLinux.cpp
    duilib/Platform/Cairo/Canvas.cpp)
add_library(Nim::UI ALIAS NimDui)
target_include_directories(NimDui PUBLIC "$<BUILD_INTERFACE:${nim}>" "$<INSTALL_INTERFACE:include>")
target_compile_features(NimDui PUBLIC cxx_std_17)
target_link_options(NimDui PRIVATE -Wl,-z,defs)
target_link_libraries(NimDui PUBLIC NimBase NimCore PRIVATE ${CMAKE_DL_LIBS} OpenSSL::Crypto LibXml2::LibXml2 PkgConfig::XCB)

# 安装了开发包时从系统取得头文件和链接参数。当前 WSL 也支持仅解压到构建目录的头文件。
set(NIM_LINUX_DEPS "" CACHE PATH "Root of locally extracted development packages")
pkg_check_modules(UI_LIBS QUIET IMPORTED_TARGET cairo-xcb pangocairo xkbcommon-x11 libarchive)
if(NOT NIM_LINUX_DEPS AND NOT UI_LIBS_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/build/linux-deps/usr/include/cairo/cairo.h")
    set(NIM_LINUX_DEPS "${CMAKE_SOURCE_DIR}/build/linux-deps/usr")
endif()

if(NIM_LINUX_DEPS)
    include("${CMAKE_CURRENT_LIST_DIR}/LocalLinuxDeps.cmake")
else()
    if(NOT UI_LIBS_FOUND)
        message(FATAL_ERROR "Missing cairo-xcb, pangocairo, xkbcommon-x11 or libarchive. See README.md")
    endif()
    target_link_libraries(NimDui PRIVATE PkgConfig::UI_LIBS)
    pkg_check_modules(XIM QUIET IMPORTED_TARGET xcb-imdkit)
    if(XIM_FOUND)
        target_link_libraries(NimDui PRIVATE PkgConfig::XIM)
        target_compile_definitions(NimDui PRIVATE NIM_XIM=1)
    endif()
endif()


pkg_check_modules(NIM_MONITORS QUIET IMPORTED_TARGET x11 xrandr>=1.5)
if(NIM_MONITORS_FOUND)
    target_link_libraries(NimDui PRIVATE PkgConfig::NIM_MONITORS)
    target_compile_definitions(NimDui PRIVATE NIM_XRANDR=1)
endif()

if(NIM_ENABLE_ACCESSIBILITY)
    target_sources(NimDui PRIVATE
        duilib/Platform/Linux/Accessibility/WSAccessibleLinux.cpp
        duilib/Platform/Linux/Accessibility/WSAtspi.cpp
        duilib/Platform/Linux/Accessibility/WSAtspiMethods.cpp
        duilib/Platform/Linux/Accessibility/WSAtspiSchema.cpp)
    if(NIM_LINUX_DEPS)
        target_link_libraries(NimDui PRIVATE -l:libgio-2.0.so.0)
    else()
        pkg_check_modules(NIM_GIO REQUIRED IMPORTED_TARGET gio-2.0)
        target_link_libraries(NimDui PRIVATE PkgConfig::NIM_GIO)
    endif()
endif()
