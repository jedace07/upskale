# Where each part of Upskale goes. The build tree mirrors the installed layout, so the
# app finds its worker and the worker finds its model without installing

include(GNUInstallDirs)

set(UPSKALE_APP_ID io.github.jedace07.Upskale)
set(UPSKALE_APP_NAME upskale)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR})

set(UPSKALE_INSTALL_BINDIR ${CMAKE_INSTALL_BINDIR})
set(UPSKALE_INSTALL_MODELDIR ${CMAKE_INSTALL_DATADIR}/upskale/models)
set(UPSKALE_INSTALL_LICENSEDIR ${CMAKE_INSTALL_DATADIR}/licenses/${UPSKALE_APP_ID})
set(UPSKALE_BUILD_BINDIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
set(UPSKALE_BUILD_MODELDIR ${CMAKE_BINARY_DIR}/${UPSKALE_INSTALL_MODELDIR})

# Upskale's own license and the notices of what every build links or bundles
set(_upskale_licenses ${PROJECT_SOURCE_DIR}/packaging/licenses)
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION ${UPSKALE_INSTALL_LICENSEDIR} RENAME Upskale.txt)
install(FILES ${_upskale_licenses}/README.md DESTINATION ${UPSKALE_INSTALL_LICENSEDIR})
install(DIRECTORY ${_upskale_licenses}/Qt DESTINATION ${UPSKALE_INSTALL_LICENSEDIR})

# Desktop integration, which Flatpak exports and distributions can use as is
set(_upskale_desktop ${PROJECT_SOURCE_DIR}/flatpak)
install(FILES ${_upskale_desktop}/${UPSKALE_APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${_upskale_desktop}/${UPSKALE_APP_ID}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES ${_upskale_desktop}/${UPSKALE_APP_ID}.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
