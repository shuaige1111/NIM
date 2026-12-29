# 插件只依赖 C 接口和头文件封装，既有资源编译步骤可以直接复用。
function(nim_add_plugin target)
    cmake_parse_arguments(PLUGIN "" "MANIFEST;RESOURCES" "SOURCES" ${ARGN})
    if(NOT PLUGIN_MANIFEST OR NOT PLUGIN_SOURCES OR PLUGIN_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "nim_add_plugin expects SOURCES, MANIFEST and optional RESOURCES")
    endif()
    get_filename_component(manifest "${PLUGIN_MANIFEST}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest}")
    file(READ "${manifest}" data)
    string(ASCII 239 187 191 bom)
    string(REGEX REPLACE "^${bom}" "" data "${data}")
    string(JSON api GET "${data}" pluginApi)
    string(JSON id GET "${data}" id)
    string(JSON library ERROR_VARIABLE missing GET "${data}" library)
    if(missing)
        set(library "${target}")
    endif()
    if(NOT api STREQUAL "1" OR NOT id MATCHES "^[a-zA-Z0-9_-][a-zA-Z0-9_.-]*$" OR
       NOT library MATCHES "^[a-zA-Z0-9_-][a-zA-Z0-9_.-]*$")
        message(FATAL_ERROR "Invalid NIM plugin manifest")
    endif()
    add_library(${target} MODULE ${PLUGIN_SOURCES})
    target_link_libraries(${target} PRIVATE Nim::Plugin)
    target_compile_features(${target} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8 /EHsc)
    endif()
    if(PLUGIN_RESOURCES)
        nim_embed_resources(${target} "${PLUGIN_RESOURCES}")
    endif()
    if(NOT NIM_PLUGIN_OUTPUT_DIRECTORY)
        set(NIM_PLUGIN_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/plugins")
    endif()
    set_target_properties(${target} PROPERTIES PREFIX "" OUTPUT_NAME "${library}"
        LIBRARY_OUTPUT_DIRECTORY "${NIM_PLUGIN_OUTPUT_DIRECTORY}/${id}"
        RUNTIME_OUTPUT_DIRECTORY "${NIM_PLUGIN_OUTPUT_DIRECTORY}/${id}"
        CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES
        BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
    add_custom_target(${target}_manifest
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:${target}>"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${manifest}" "$<TARGET_FILE_DIR:${target}>/plugin.json"
        DEPENDS "${manifest}" VERBATIM)
    add_dependencies(${target} ${target}_manifest)
    install(TARGETS ${target} LIBRARY DESTINATION "plugins/${id}" RUNTIME DESTINATION "plugins/${id}")
    install(FILES "${manifest}" DESTINATION "plugins/${id}" RENAME plugin.json)
endfunction()
