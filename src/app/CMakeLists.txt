# The desktop application, which is also the Upskale QML module that holds the shells

configure_file(version.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp @ONLY)

qt_add_executable(upskale
    main.cpp
    dialogs.cpp
    dialogs.hpp
    file_transfer.cpp
    file_transfer.hpp
    icons.cpp
    icons.hpp
    image_queue.cpp
    image_queue.hpp
    preferences.cpp
    preferences.hpp
    preview.cpp
    preview.hpp
    shell.cpp
    shell.hpp
    worker_host.cpp
    worker_host.hpp
)

set_target_properties(upskale PROPERTIES
    OUTPUT_NAME ${UPSKALE_APP_NAME}
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)

# The app icon, rendered from flatpak/io.github.jedace07.Upskale.svg
set(windows_icon ${PROJECT_SOURCE_DIR}/packaging/windows/Upskale.ico)
set(macos_icon ${PROJECT_SOURCE_DIR}/packaging/macos/Upskale.icns)

if(WIN32)
    # Qt gives every window the IDI_ICON1 resource as its icon
    set(UPSKALE_RC_ICON "IDI_ICON1 ICON \"${windows_icon}\"")
    configure_file(upskale.rc.in ${CMAKE_CURRENT_BINARY_DIR}/generated/upskale.rc @ONLY)
    target_sources(upskale PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated/upskale.rc)
endif()

if(APPLE)
    set_target_properties(upskale PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in
        MACOSX_BUNDLE_GUI_IDENTIFIER ${UPSKALE_APP_ID}
        MACOSX_BUNDLE_BUNDLE_NAME Upskale
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_COPYRIGHT "Mozilla Public License 2.0"
    )
    set_source_files_properties(${macos_icon} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(upskale PROPERTIES MACOSX_BUNDLE_ICON_FILE Upskale.icns)
    target_sources(upskale PRIVATE ${macos_icon})
endif()

# The Kirigami shell only loads on a Qt that has Kirigami, which only the Linux runtime has
set(shells_dir ${PROJECT_SOURCE_DIR}/src/qml/shells)
set(shell_files Fusion.qml MacOS.qml Windows.qml)
if(LINUX)
    list(APPEND shell_files KirigamiShell.qml kde/KdeSettings.qml kde/KdeWorkspace.qml)
endif()

# The shells are loaded by URL, so they stay internal to the module
set(shells)
foreach(file IN LISTS shell_files)
    set_source_files_properties(${shells_dir}/${file} PROPERTIES
        QT_RESOURCE_ALIAS shells/${file}
        QT_QML_INTERNAL_TYPE TRUE
    )
    list(APPEND shells ${shells_dir}/${file})
endforeach()

# The import scan links static QML plugins, but the views plugin is linked below and
# imported in main.cpp, and every other module, Kirigami included, loads at runtime
qt_add_qml_module(upskale
    URI Upskale
    VERSION 1.0
    NO_IMPORT_SCAN
    SOURCES
        app_controller.cpp
        app_controller.hpp
    QML_FILES ${shells}
)

# Breeze icons for systems without a freedesktop icon theme
file(GLOB_RECURSE icon_files CONFIGURE_DEPENDS
    ${PROJECT_SOURCE_DIR}/src/icons/*.svg
    ${PROJECT_SOURCE_DIR}/src/icons/*/index.theme
)
qt_add_resources(upskale icons
    PREFIX /icons
    BASE ${PROJECT_SOURCE_DIR}/src/icons
    FILES ${icon_files}
)

target_include_directories(upskale PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(upskale PRIVATE
    upskale_options
    upskale_common
    upskale_viewsplugin
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

if(LINUX)
    target_link_libraries(upskale PRIVATE Qt6::DBus Qt6::Widgets)
    target_compile_definitions(upskale PRIVATE UPSKALE_KDE_STYLE)
endif()

# Nothing calls QtSvg, but Apple's linker keeps the dependency, which is how
# macdeployqt knows to ship it and its icon engine for the bundled Breeze icons
if(APPLE)
    target_link_libraries(upskale PRIVATE Qt6::Svg)
endif()

upskale_public_qml(upskale)
upskale_check_public_qt_abi(upskale)

# The bundle holds the worker and the model too, since they are built into it
install(TARGETS upskale
    RUNTIME DESTINATION ${UPSKALE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
)

# The installer's shortcuts point at the icon beside the executable
if(WIN32)
    install(FILES ${windows_icon} DESTINATION ${UPSKALE_INSTALL_BINDIR})
endif()
