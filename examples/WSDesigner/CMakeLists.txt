nim_add_application(WSDesigner
    SOURCES WSMain.cpp WSDesigner.cpp WSDesignerXml.cpp WSDesignerCatalog.cpp
            WSDesignerProperties.cpp WSDesignerTable.cpp WSDesignerCanvas.cpp WSDesignerLayout.cpp
    RESOURCES resources)
if(WIN32)
    target_sources(WSDesigner PRIVATE WSXmlWin32.cpp)
    target_compile_options(WSDesigner PRIVATE /wd4251)
    target_link_libraries(WSDesigner PRIVATE ole32 xmllite shlwapi)
else()
    find_package(LibXml2 REQUIRED)
    target_sources(WSDesigner PRIVATE WSXmlLinux.cpp)
    target_link_libraries(WSDesigner PRIVATE LibXml2::LibXml2)
endif()
