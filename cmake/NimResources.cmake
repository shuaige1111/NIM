# 把指定目录编入目标程序。源文件增删会更新清单，改内容只重建资源及其使用者。
function(nim_embed_resources target directory)
    get_filename_component(root "${directory}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/${target}_resources")
    set(module "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    file(MAKE_DIRECTORY "${generated}")
    file(GLOB_RECURSE inputs CONFIGURE_DEPENDS LIST_DIRECTORIES false RELATIVE "${root}"
        "${root}/themes/*.xml" "${root}/lang/*.ini"
        "${root}/*.png" "${root}/*.bmp" "${root}/*.gif" "${root}/*.jpg" "${root}/*.jpeg"
        "${root}/*.ico" "${root}/*.cur" "${root}/*.ttf" "${root}/*.otf")
    if(NOT inputs)
        message(FATAL_ERROR "No NIM resources found in ${root}")
    endif()
    list(SORT inputs)
    set(dependencies ${inputs})
    list(TRANSFORM dependencies PREPEND "${root}/")
    set(manifest "${generated}/files.txt")
    file(GENERATE OUTPUT "${manifest}" CONTENT "${inputs}")
    set(header "${generated}/NimEmbeddedResources.h")
    add_custom_command(
        OUTPUT "${header}"
        COMMAND "${CMAKE_COMMAND}" "-DOUTPUT_DIR=${generated}" -P "${module}/CompileResources.cmake"
        WORKING_DIRECTORY "${root}"
        DEPENDS "${manifest}" ${dependencies}
            "${module}/CompileResources.cmake" "${module}/NimEmbeddedResources.h.in"
        COMMENT "Embedding NIM resources in ${target}"
        VERBATIM)
    target_sources(${target} PRIVATE "${header}")
    target_include_directories(${target} PRIVATE "${generated}")
endfunction()

# 许可文本从各自的上游文件生成，库升级后随下一次构建更新。
function(nim_embed_notices target)
    set(module "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/${target}_resources")
    file(MAKE_DIRECTORY "${generated}")
    if(NOT EXISTS "${module}/../duilib_license.txt")
        # 使用安装后的 SDK 时，Nim::UI 已经公开当前平台的声明头文件。
        target_link_libraries(${target} PRIVATE Nim::UI)
        return()
    endif()
    set(notices "")
    foreach(item IN ITEMS "NIM Duilib Framework|LICENSE" "DuiLib|duilib_license.txt"
            "DirectUI|directui_license.txt" "Nayuki QR Code generator|third_party/qrcodegen/LICENSE"
            "Feather icons|third_party/feather/LICENSE"
            "spdlog|third_party/spdlog/LICENSE" "fmt|third_party/spdlog/LICENSE-fmt")
        string(REPLACE "|" ";" pair "${item}")
        list(GET pair 0 name)
        list(GET pair 1 relative)
        set(path "${module}/../${relative}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
        file(READ "${path}" license)
        string(APPEND notices "----- ${name} -----\n\n${license}\n\n")
    endforeach()
    foreach(path IN LISTS ARGN)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
        file(READ "${path}" license)
        string(APPEND notices "----- xcb-imdkit -----\n\n${license}\n\n")
    endforeach()
    # configure_file 只统一模板本身的行尾，插入的多行声明也要用 CRLF。
    string(REPLACE "\r" "" notices "${notices}")
    string(REPLACE "\n" "\r\n" notices "${notices}")
    configure_file("${module}/NimNotices.h.in" "${generated}/NimNotices.h" @ONLY NEWLINE_STYLE CRLF)
    target_include_directories(${target} PRIVATE "${generated}")
endfunction()

# 统一桌面程序的入口、资源和依赖，应用只需提供一个标准 main。
function(nim_add_application target)
    cmake_parse_arguments(APP "COMPONENTS" "RESOURCES" "SOURCES" ${ARGN})
    if(NOT TARGET Nim::UI OR NOT APP_SOURCES OR APP_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "nim_add_application expects Nim::UI, SOURCES and optional RESOURCES")
    endif()
    add_executable(${target} ${APP_SOURCES})
    target_link_libraries(${target} PRIVATE Nim::UI)
    if(APP_COMPONENTS)
        target_link_libraries(${target} PRIVATE Nim::Components)
    endif()
    if(MSVC)
        set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE TRUE
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
        target_compile_options(${target} PRIVATE /utf-8 /EHsc)
        target_link_options(${target} PRIVATE /ENTRY:mainCRTStartup)
    endif()
    if(APP_RESOURCES)
        nim_embed_resources(${target} "${APP_RESOURCES}")
    endif()
    get_target_property(is_imported Nim::UI IMPORTED)
    if(is_imported)
        if(APP_COMPONENTS)
            nim_copy_runtime(${target} Components)
        else()
            nim_copy_runtime(${target} UI)
        endif()
    endif()
endfunction()
