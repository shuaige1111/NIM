cmake_minimum_required(VERSION 3.20)

# 覆盖库内维护的 WS 控件、绘制适配和示例，避免批量改写第三方源码。
get_filename_component(nim "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
file(GLOB sources
    "${nim}/ui_components/*.h"
    "${nim}/ui_components/*/*.h"
    "${nim}/ui_components/*/*.cpp"
    "${nim}/ui_components/Platform/*/*.cpp"
    "${nim}/ui_components/Platform/*/*.h"
    "${nim}/examples/Components/*.cpp"
    "${nim}/examples/Browser/*.cpp"
    "${nim}/cmake/NimBrowserMain.cpp"
    "${nim}/core/WS*.h"
    "${nim}/core/WS*.cpp"
    "${nim}/core/NimVersion.cpp"
    "${nim}/core/NimBuild.cpp"
    "${nim}/core/NimBuild.h"
    "${nim}/examples/SDK/*.cpp"
    "${nim}/examples/Plugin/*.cpp"
    "${nim}/examples/PluginHost/*.cpp"
    "${nim}/duilib/Accessibility/*.cpp"
    "${nim}/duilib/Accessibility/*.h"
    "${nim}/duilib/Plugins/*.cpp"
    "${nim}/duilib/Plugins/*.h"
    "${nim}/duilib/Platform/*/Accessibility/*.cpp"
    "${nim}/duilib/Platform/*/Accessibility/*.h"
    "${nim}/examples/SDK/*.h"
    "${nim}/duilib/Control/WS*.h"
    "${nim}/duilib/Control/WS*.cpp"
    "${nim}/duilib/Widgets/WS*.h"
    "${nim}/duilib/Widgets/WS*.cpp"
    "${nim}/duilib/Platform/*.h"
    "${nim}/duilib/Platform/*/*.h"
    "${nim}/duilib/Platform/*/*.cpp"
    "${nim}/duilib/Portable/*.h"
    "${nim}/duilib/Portable/*.cpp"
    "${nim}/examples/WSDesigner/WS*.h"
    "${nim}/examples/WSDesigner/WS*.cpp"
    "${nim}/examples/WSGallery/WS*.h"
    "${nim}/examples/WSGallery/WS*.cpp")
file(GLOB_RECURSE layouts "${nim}/examples/Components/resources/*.xml" "${nim}/examples/Browser/resources/*.xml" "${nim}/examples/SDK/resources/*.xml" "${nim}/examples/WSDesigner/layouts/*.xml" "${nim}/examples/WSGallery/resources/*.xml" "${nim}/examples/WSDesigner/resources/*.xml")

find_program(WS_FORMATTER NAMES clang-format-18 clang-format-17 clang-format-16 clang-format-15 clang-format
    HINTS "${nim}/build/author-tools" "$ENV{VSINSTALLDIR}/VC/Tools/Llvm/x64/bin"
          "C:/Program Files (x86)/Microsoft Visual Studio/2019/Community/VC/Tools/Llvm/x64/bin"
    REQUIRED)
execute_process(COMMAND "${WS_FORMATTER}" --version OUTPUT_VARIABLE formatter_version)
string(REGEX MATCH "version ([0-9]+)" version_match "${formatter_version}")
if(NOT version_match OR CMAKE_MATCH_1 LESS 15)
    message(FATAL_ERROR "Use clang-format 15 or newer for InsertBraces")
endif()
# 先补全语句体，再按 Allman 风格整理新增的花括号。
foreach(pass RANGE 1 2)
    execute_process(COMMAND "${WS_FORMATTER}" -style=file -i ${sources}
        COMMAND_ERROR_IS_FATAL ANY)
endforeach()

# 不同版本的 clang-format 对空行和 BOM 的处理略有差别，最后统一写回。
string(ASCII 239 187 191 bom)
foreach(path IN LISTS sources layouts)
    file(READ "${path}" data)
    string(REGEX REPLACE "^${bom}" "" data "${data}")
    string(REPLACE "\r" "" data "${data}")
    if(path IN_LIST sources)
        string(REGEX REPLACE "\n}\n([^\n])" "\n}\n\n\\1" data "${data}")
        string(REGEX REPLACE "\n};\n(class|struct|enum|//)" "\n};\n\n\\1" data "${data}")
        string(REGEX REPLACE "([^\n])\n  (protected|private):" "\\1\n\n  \\2:" data "${data}")
    endif()
    string(REGEX REPLACE "\n+$" "" data "${data}")
    string(APPEND data "\n")
    # Windows 的 file(WRITE) 使用文本模式，自行写入 CRLF。
    if(NOT CMAKE_HOST_WIN32)
        string(REPLACE "\n" "\r\n" data "${data}")
    endif()
    file(WRITE "${path}" "${bom}${data}")
endforeach()
