# Where each part of Upskale goes on each platform. The build tree mirrors the installed
# layout, so the app finds its worker and the worker finds its model without installing

include(GNUInstallDirs)

set(UPSKALE_APP_ID io.github.jedace07.Upskale)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR})

if(APPLE)
    # One app bundle, with the worker beside the app and the data in Contents/Resources
    set(UPSKALE_APP_NAME Upskale)
    set(UPSKALE_BUNDLE_DIR ${UPSKALE_APP_NAME}.app/Contents)
    set(UPSKALE_INSTALL_BINDIR ${UPSKALE_BUNDLE_DIR}/MacOS)
    set(UPSKALE_INSTALL_MODELDIR ${UPSKALE_BUNDLE_DIR}/Resources/models)
    set(UPSKALE_INSTALL_LICENSEDIR ${UPSKALE_BUNDLE_DIR}/Resources/licenses)
    set(UPSKALE_BUILD_BINDIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${UPSKALE_INSTALL_BINDIR})
    set(UPSKALE_BUILD_MODELDIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${UPSKALE_INSTALL_MODELDIR})
elseif(WIN32)
    # One folder with the executables, their DLLs, the model and the notices
    set(UPSKALE_APP_NAME Upskale)
    set(UPSKALE_INSTALL_BINDIR .)
    set(UPSKALE_INSTALL_MODELDIR models)
    set(UPSKALE_INSTALL_LICENSEDIR licenses)
    set(UPSKALE_BUILD_BINDIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
    set(UPSKALE_BUILD_MODELDIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/models)
else()
    set(UPSKALE_APP_NAME upskale)
    set(UPSKALE_INSTALL_BINDIR ${CMAKE_INSTALL_BINDIR})
    set(UPSKALE_INSTALL_MODELDIR ${CMAKE_INSTALL_DATADIR}/upskale/models)
    set(UPSKALE_INSTALL_LICENSEDIR ${CMAKE_INSTALL_DATADIR}/licenses/${UPSKALE_APP_ID})
    set(UPSKALE_BUILD_BINDIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
    set(UPSKALE_BUILD_MODELDIR ${CMAKE_BINARY_DIR}/${UPSKALE_INSTALL_MODELDIR})
endif()

# Upskale's own license, and the notices of what every package bundles
set(_upskale_licenses ${PROJECT_SOURCE_DIR}/packaging/licenses)
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION ${UPSKALE_INSTALL_LICENSEDIR} RENAME Upskale.txt)
install(FILES ${_upskale_licenses}/README.md DESTINATION ${UPSKALE_INSTALL_LICENSEDIR})
install(DIRECTORY ${_upskale_licenses}/Breeze DESTINATION ${UPSKALE_INSTALL_LICENSEDIR})

# The LGPL texts cover the Breeze icons compiled into the app everywhere, and the Qt
# libraries the Windows and macOS packages carry
install(DIRECTORY ${_upskale_licenses}/Qt DESTINATION ${UPSKALE_INSTALL_LICENSEDIR})

if(WIN32)
    install(FILES ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_SOURCE_DIR}/README.md DESTINATION .)

    # The C++ runtime, and the OpenMP runtime that ncnn's CPU threads use, ship beside
    # the executables so the installer needs no Visual C++ redistributable
    set(CMAKE_INSTALL_OPENMP_LIBRARIES TRUE)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ${UPSKALE_INSTALL_BINDIR})
    set(CMAKE_INSTALL_UCRT_LIBRARIES FALSE)
    include(InstallRequiredSystemLibraries)
endif()

if(LINUX)
    # Desktop integration, which Flatpak exports and distributions can use as is
    set(_upskale_desktop ${PROJECT_SOURCE_DIR}/flatpak)
    install(FILES ${_upskale_desktop}/${UPSKALE_APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES ${_upskale_desktop}/${UPSKALE_APP_ID}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    install(FILES ${_upskale_desktop}/${UPSKALE_APP_ID}.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()
