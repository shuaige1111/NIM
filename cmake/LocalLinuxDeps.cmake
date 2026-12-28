# Ubuntu 20.04 开发环境的备用配置，仅在缺少开发包时使用。
# 使用本地头文件和系统的动态库，避免修改系统安装目录。
set(inc "${NIM_LINUX_DEPS}/include")
set(lib "${NIM_LINUX_DEPS}/lib/${CMAKE_LIBRARY_ARCHITECTURE}")
find_path(XCB_HEADER_DIR xcb.h PATH_SUFFIXES xcb REQUIRED)
target_include_directories(NimDui SYSTEM PRIVATE "${XCB_HEADER_DIR}" "${inc}" "${inc}/cairo" "${inc}/pango-1.0"
    "${inc}/glib-2.0" "${inc}/harfbuzz" "${lib}/glib-2.0/include")
target_link_libraries(NimDui PRIVATE
    -l:libcairo.so.2 -l:libpangocairo-1.0.so.0 -l:libpango-1.0.so.0
    -l:libglib-2.0.so.0 -l:libgobject-2.0.so.0 -l:libxkbcommon.so.0 -l:libxkbcommon-x11.so.0
    -l:libarchive.so.13)
if(EXISTS "${lib}/libxcb-imdkit.so.0")
    target_compile_definitions(NimDui PRIVATE NIM_XIM=1)
    target_link_libraries(NimDui PRIVATE "${lib}/libxcb-imdkit.so.0")
    set_target_properties(NimDui PROPERTIES BUILD_WITH_INSTALL_RPATH YES INSTALL_RPATH "$ORIGIN")
    set_property(TARGET NimDui PROPERTY NIM_XIM_NOTICE
        "${NIM_LINUX_DEPS}/share/doc/libxcb-imdkit0/copyright")
    add_custom_command(TARGET NimDui POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${lib}/libxcb-imdkit.so.0" "$<TARGET_FILE_DIR:NimDui>/libxcb-imdkit.so.0" VERBATIM)
endif()
