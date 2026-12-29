nim_add_application(WSGallery
    SOURCES WSMain.cpp WSGalleryData.cpp WSGalleryExtensions.cpp WSGalleryCatalog.cpp
            WSGalleryDemos.cpp WSGalleryFiles.cpp WSGalleryCode.cpp
    RESOURCES resources)
if(MSVC)
    target_compile_options(WSGallery PRIVATE /wd4251)
endif()
