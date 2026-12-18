# The shared views as the Upskale.Views QML module, read in place from the Python package

set(views_dir ${UPSKALE_PYTHON_UI}/qml/Upskale/Views)
set(view_files
    AdvancedSettings.qml
    AppActions.qml
    ComparisonView.qml
    DiagnosticsDialog.qml
    DiagnosticsView.qml
    EmptyState.qml
    FilePickers.qml
    ImageDropArea.qml
    OutputFolderField.qml
    QueueDelegate.qml
    QueuePanel.qml
    ScaleChoices.qml
    ScaleSettings.qml
    SectionHeading.qml
    SettingsPanel.qml
    StatusView.qml
    Tokens.qml
    Workspace.qml
)

set(views)
foreach(file IN LISTS view_files)
    set_source_files_properties(${views_dir}/${file} PROPERTIES QT_RESOURCE_ALIAS ${file})
    list(APPEND views ${views_dir}/${file})
endforeach()

set_source_files_properties(${views_dir}/ScaleChoices.qml ${views_dir}/Tokens.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(upskale_views
    URI Upskale.Views
    VERSION 1.0
    STATIC
    CLASS_NAME UpskaleViewsPlugin
    QML_FILES ${views}
)

target_link_libraries(upskale_views PRIVATE upskale_options)
upskale_public_qml(upskale_views)
