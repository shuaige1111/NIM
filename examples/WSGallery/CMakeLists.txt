nim_add_application(WSGallery
    SOURCES WSMain.cpp WSGalleryData.cpp WSGalleryExtensions.cpp WSGalleryCatalog.cpp
            WSGalleryDemos.cpp WSGalleryFiles.cpp WSGalleryCode.cpp
    RESOURCES resources)
if(TARGET Nim::Components)
    target_link_libraries(WSGallery PRIVATE Nim::Components)
    target_compile_definitions(WSGallery PRIVATE NIM_DESKTOP_COMPONENTS)
endif()
if(MSVC)
    target_compile_options(WSGallery PRIVATE /wd4251)
endif()
