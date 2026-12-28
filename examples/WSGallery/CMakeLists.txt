# 示例与宿主共用 NimDui 动态库，独立构建默认启用。
if(WIN32)
    add_executable(WSGallery WIN32 WSMainWin32.cpp)
    target_compile_options(WSGallery PRIVATE /utf-8 /EHsc /wd4251)
    target_link_libraries(WSGallery PRIVATE ole32 comctl32)
else()
    add_executable(WSGallery WSMainLinux.cpp)
endif()

target_sources(WSGallery PRIVATE
    WSGalleryData.cpp WSGalleryExtensions.cpp WSGalleryCatalog.cpp
    WSGalleryDemos.cpp WSGalleryFiles.cpp WSGalleryCode.cpp)
target_link_libraries(WSGallery PRIVATE Nim::UI)
nim_embed_resources(WSGallery "${CMAKE_CURRENT_SOURCE_DIR}/resources")
