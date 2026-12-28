cmake_minimum_required(VERSION 3.20)

# 只处理 WS 新代码。老的 Win32 模块沿用原文件的缩进风格。
get_filename_component(nim "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
file(GLOB sources
    "${nim}/core/WS*.h"
    "${nim}/core/WS*.cpp"
    "${nim}/duilib/Control/WS*.h"
    "${nim}/duilib/Control/WS*.cpp"
    "${nim}/duilib/Widgets/WS*.h"
    "${nim}/duilib/Widgets/WS*.cpp"
    "${nim}/duilib/Platform/*/WS*.h"
    "${nim}/duilib/Platform/*/WS*.cpp"
    "${nim}/duilib/Platform/RenderTarget.h"
    "${nim}/duilib/Platform/WSFileDialog.h"
    "${nim}/duilib/Platform/Skia/*.h"
    "${nim}/duilib/Platform/Skia/*.cpp"
    "${nim}/duilib/Platform/X11/SkiaWindow.*"
    "${nim}/duilib/Platform/X11/WindowSurface.h"
    "${nim}/duilib/Portable/Renderer.h"
    "${nim}/duilib/Portable/Renderer.cpp"
    "${nim}/examples/WSGallery/WS*.h"
    "${nim}/examples/WSGallery/WS*.cpp")
file(GLOB_RECURSE layouts "${nim}/examples/WSGallery/resources/*.xml")

find_program(WS_FORMATTER NAMES clang-format
    HINTS "$ENV{VSINSTALLDIR}/VC/Tools/Llvm/x64/bin"
          "C:/Program Files (x86)/Microsoft Visual Studio/2019/Community/VC/Tools/Llvm/x64/bin"
    REQUIRED)
execute_process(COMMAND "${WS_FORMATTER}" -style=file -i ${sources}
    COMMAND_ERROR_IS_FATAL ANY)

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
