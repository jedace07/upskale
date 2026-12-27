# The desktop application and its Upskale QML module

configure_file(version.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp @ONLY)

qt_add_executable(upskale
    main.cpp
    file_transfer.cpp
    file_transfer.hpp
    image_queue.cpp
    image_queue.hpp
    preferences.cpp
    preferences.hpp
    preview.cpp
    preview.hpp
    worker_host.cpp
    worker_host.hpp
)

set_target_properties(upskale PROPERTIES OUTPUT_NAME ${UPSKALE_APP_NAME})

set(qml_dir ${PROJECT_SOURCE_DIR}/src/qml)
set(qml_files
    AppActions.qml
    ComparisonView.qml
    DiagnosticsView.qml
    FilePickers.qml
    ImageDropArea.qml
    Main.qml
    OutputFolderField.qml
    QueueDelegate.qml
    QueuePanel.qml
    ScaleChoices.qml
    SettingsForm.qml
    StatusView.qml
    Workspace.qml
)

set(qml_sources)
foreach(file IN LISTS qml_files)
    set_source_files_properties(${qml_dir}/${file} PROPERTIES QT_RESOURCE_ALIAS ${file})
    list(APPEND qml_sources ${qml_dir}/${file})
endforeach()

set_source_files_properties(${qml_dir}/ScaleChoices.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# The import scan links static QML plugins, whereas Kirigami and Qt Quick load at runtime
qt_add_qml_module(upskale
    URI Upskale
    VERSION 1.0
    NO_IMPORT_SCAN
    SOURCES
        app_controller.cpp
        app_controller.hpp
    QML_FILES ${qml_sources}
)

target_include_directories(upskale PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(upskale PRIVATE
    upskale_options
    upskale_common
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Widgets
)

upskale_public_qml(upskale)
upskale_check_public_qt_abi(upskale)

install(TARGETS upskale RUNTIME DESTINATION ${UPSKALE_INSTALL_BINDIR})
