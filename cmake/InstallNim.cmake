# 把供其他工程使用的头文件和动态库复制到指定目录，不引入示例和实现文件。
function(nim_install_ui)
    if(NOT nim_standalone)
        return()
    endif()

    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" cpu)
    if(MSVC_CXX_ARCHITECTURE_ID)
        string(TOLOWER "${MSVC_CXX_ARCHITECTURE_ID}" cpu)
    endif()
    if(cpu MATCHES "^(x86_64|amd64|x64)$")
        set(cpu x64)
    elseif(cpu MATCHES "^(aarch64|arm64)$")
        set(cpu arm64)
    endif()

    if(WIN32)
        set(platform "windows-${cpu}")
        set(lib_dir "lib/${platform}/$<CONFIG>")
    else()
        set(platform "linux-${cpu}")
        set(lib_dir "lib/${platform}")
    endif()

    install(DIRECTORY base core duilib runtime DESTINATION include
        FILES_MATCHING PATTERN "*.h"
        PATTERN "duilib/Platform/RenderTarget.h" EXCLUDE
        PATTERN "duilib/Platform/WSFileDialog.h" EXCLUDE
        PATTERN "duilib/Platform/Win32/WSWinRenderTarget.h" EXCLUDE
        PATTERN "duilib/Platform/Skia" EXCLUDE
        PATTERN "duilib/Platform/Cairo" EXCLUDE
        PATTERN "duilib/Platform/X11" EXCLUDE
        PATTERN "duilib/StdAfx.h" EXCLUDE)
    set(modules NimCore NimBase NimDui)
    if(TARGET NimSkia)
        list(APPEND modules NimSkia)
        if(WIN32)
            get_target_property(icu_data NimSkia NIM_ICU_DATA)
            install(FILES "${icu_data}" DESTINATION "${lib_dir}")
        endif()
    endif()
    set_target_properties(NimCore PROPERTIES EXPORT_NAME Core)
    set_target_properties(NimBase PROPERTIES EXPORT_NAME Base)
    set_target_properties(NimDui PROPERTIES EXPORT_NAME UI)
    if(TARGET NimSkia)
        set_target_properties(NimSkia PROPERTIES EXPORT_NAME Skia)
    endif()
    target_include_directories(NimDui INTERFACE "$<INSTALL_INTERFACE:include/notices/${platform}>")
    install(TARGETS ${modules} EXPORT NimTargets
        RUNTIME DESTINATION "${lib_dir}"
        ARCHIVE DESTINATION "${lib_dir}"
        LIBRARY DESTINATION "${lib_dir}")

    # 可选的输入法运行库和声明必须与本次编译使用的依赖一致。
    set(extra_notices "")
    get_target_property(xim_notice NimDui NIM_XIM_NOTICE)
    if(xim_notice AND EXISTS "${xim_notice}")
        install(FILES "$<TARGET_FILE_DIR:NimDui>/libxcb-imdkit.so.0" DESTINATION "${lib_dir}")
        list(APPEND extra_notices "${xim_notice}")
        if(EXISTS "/usr/share/common-licenses/LGPL-2.1")
            list(APPEND extra_notices "/usr/share/common-licenses/LGPL-2.1")
        endif()
    endif()
    nim_embed_notices(NimDui ${extra_notices})
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/NimDui_resources/NimNotices.h"
        DESTINATION "include/notices/${platform}")

    # 配置文件按平台分开。导入目标使用相对安装位置，移动 SDK 目录后无需重新生成。
    include(CMakePackageConfigHelpers)
    set(config_dir "lib/cmake/Nim")
    set(config_build "${CMAKE_CURRENT_BINARY_DIR}/nim-config")
    file(MAKE_DIRECTORY "${config_build}")
    if(xim_notice AND EXISTS "${xim_notice}")
        set(nim_xim true)
    else()
        set(nim_xim false)
    endif()
    install(EXPORT NimTargets NAMESPACE Nim:: FILE NimTargets.cmake
        DESTINATION "${config_dir}/${platform}")
    configure_package_config_file("${nim}/cmake/NimConfig.cmake.in" "${config_build}/NimConfig.cmake"
        INSTALL_DESTINATION "${config_dir}")
    configure_file("${nim}/cmake/NimRuntime.cmake.in" "${config_build}/NimRuntime.cmake" @ONLY)
    write_basic_package_version_file("${config_build}/NimConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}" COMPATIBILITY SameMajorVersion)
    install(FILES "${config_build}/NimConfig.cmake" "${config_build}/NimConfigVersion.cmake"
        "${nim}/cmake/NimResources.cmake" "${nim}/cmake/CompileResources.cmake"
        "${nim}/cmake/NimEmbeddedResources.h.in"
        DESTINATION "${config_dir}")
    install(FILES "${config_build}/NimRuntime.cmake" DESTINATION "${config_dir}/${platform}")
    install(FILES "${nim}/third_party/feather/LICENSE" DESTINATION "share/Nim/licenses" RENAME Feather.txt)
endfunction()
