set(NIM_CEF_ROOT "" CACHE PATH "Extracted official CEF binary distribution")
if(NOT NIM_CEF_ROOT)
    include("${nim}/cmake/FetchCEF.cmake")
    nim_fetch_cef(NIM_CEF_ROOT)
endif()
get_filename_component(cef "${NIM_CEF_ROOT}" ABSOLUTE)
foreach(file IN ITEMS include/capi/cef_app_capi.h include/cef_api_versions.h Resources/icudtl.dat
        Release/v8_context_snapshot.bin LICENSE.txt)
    if(NOT EXISTS "${cef}/${file}")
        message(FATAL_ERROR "Missing CEF file: ${cef}/${file}")
    endif()
endforeach()
file(STRINGS "${cef}/include/cef_api_versions.h" version REGEX "^#define CEF_API_VERSION_15000 ")
if(NOT version)
    message(FATAL_ERROR "NIM requires CEF with the stable 15000 C API")
endif()
nim_component(CEF Browser/WSBrowserRuntime.cpp Browser/WSBrowser.cpp Browser/WSBrowserClient.cpp
    Browser/WSBrowserView.cpp)
target_include_directories(NimCEF SYSTEM PRIVATE "${cef}")
target_compile_definitions(NimCEF PRIVATE CEF_API_VERSION=15000)
if(WIN32)
    target_link_libraries(NimCEF PRIVATE "${cef}/Release/libcef.lib" delayimp)
    target_link_options(NimCEF PRIVATE /DELAYLOAD:libcef.dll)
else()
    target_compile_definitions(NimCEF PRIVATE CEF_X11)
    target_link_libraries(NimCEF PRIVATE "${cef}/Release/libcef.so" PkgConfig::XCB)
    set_target_properties(NimCEF PROPERTIES INSTALL_RPATH "$ORIGIN;$ORIGIN/cef")
endif()

# 只分发运行文件。启动器原件作为 SDK 工具保存，应用目录只放重命名后的 EXE。
file(GLOB runtime CONFIGURE_DEPENDS LIST_DIRECTORIES false
    "${cef}/Release/*.dll" "${cef}/Release/*.so" "${cef}/Release/*.so.*"
    "${cef}/Release/*.bin" "${cef}/Release/*.json" "${cef}/Release/chrome-sandbox"
    "${cef}/Resources/*.pak" "${cef}/Resources/*.dat")
file(GLOB locales CONFIGURE_DEPENDS LIST_DIRECTORIES false "${cef}/Resources/locales/*.pak")
if(NOT locales)
    message(FATAL_ERROR "Missing CEF locales in ${cef}/Resources/locales")
endif()
list(APPEND runtime "${cef}/LICENSE.txt" "${cef}/CREDITS.html")
set(dest "$<TARGET_FILE_DIR:NimCEF>")
set(startup "")
if(WIN32)
    foreach(file IN ITEMS chrome_elf.dll bootstrap.exe libcef.dll libcef.lib)
        if(NOT EXISTS "${cef}/Release/${file}")
            message(FATAL_ERROR "Missing CEF startup file: ${cef}/Release/${file}")
        endif()
    endforeach()
    # bootstrap 直接导入 chrome_elf，且会检查 DLL 与 EXE 是否位于同一目录。
    set(elf "${cef}/Release/chrome_elf.dll")
    list(REMOVE_ITEM runtime "${elf}")
    set_property(TARGET NimCEF PROPERTY NIM_CEF_BOOTSTRAP "${cef}/Release/bootstrap.exe")
    set(startup COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${elf}" "${dest}/chrome_elf.dll")
endif()
set(names "")
foreach(file IN LISTS runtime)
    get_filename_component(name "${file}" NAME)
    list(APPEND names "${name}")
endforeach()
set_property(TARGET NimCEF PROPERTY NIM_CEF_FILES "${names}")
set_property(TARGET NimCEF PROPERTY NIM_CEF_LOCALES "${locales}")
# 独立依赖目标每次构建都补齐缺失文件，避免仅在重新链接动态库后才复制。
add_custom_target(NimCEFRuntime
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${dest}/cef/locales"
    ${startup}
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${runtime} "${dest}/cef"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${locales} "${dest}/cef/locales"
    VERBATIM)
add_dependencies(NimCEF NimCEFRuntime)
include("${nim}/cmake/NimBrowser.cmake")
if(NIM_BUILD_COMPONENT_EXAMPLES)
    add_subdirectory("${nim}/examples/Browser" "${CMAKE_CURRENT_BINARY_DIR}/examples/Browser")
endif()
