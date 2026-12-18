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
    preview.cpp
    preview.hpp
    session.cpp
    session.hpp
    settings.cpp
    settings.hpp
    shell.cpp
    shell.hpp
    worker_host.cpp
    worker_host.hpp
)

set_target_properties(upskale PROPERTIES WIN32_EXECUTABLE ON)

# The Kirigami shell only loads on a Qt that has Kirigami, which only the Linux runtime has
set(shells_dir ${UPSKALE_PYTHON_UI}/qml/shells)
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
        controller.cpp
        controller.hpp
    QML_FILES ${shells}
)

# Breeze icons for systems without a freedesktop icon theme
file(GLOB_RECURSE icon_files CONFIGURE_DEPENDS
    ${UPSKALE_PYTHON_UI}/icons/*.svg
    ${UPSKALE_PYTHON_UI}/icons/*/index.theme
)
qt_add_resources(upskale icons
    PREFIX /icons
    BASE ${UPSKALE_PYTHON_UI}/icons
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

upskale_public_qml(upskale)
upskale_check_public_qt_abi(upskale)

install(TARGETS upskale RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
