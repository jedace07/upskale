cmake_minimum_required(VERSION 3.28)

project(Upskale
    VERSION 0.1.0
    DESCRIPTION "A Qt Quick image upscaler powered by ncnn"
    HOMEPAGE_URL "https://github.com/jedace07/upskale"
    LANGUAGES CXX
)

# Upskale's own targets ask for C++23 through upskale_options, so dependencies built
# from source, such as ncnn, keep the standard they were written for
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Released as the project version plus this pre-release suffix, such as -beta.1, which
# packages and release tags use as the full version
set(UPSKALE_VERSION_SUFFIX "")
set(UPSKALE_VERSION ${PROJECT_VERSION}${UPSKALE_VERSION_SUFFIX})

# Packages for macOS need this release of macOS or newer
set(CMAKE_OSX_DEPLOYMENT_TARGET 14.0 CACHE STRING "Oldest macOS release to support")

find_package(Qt6 6.11 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

# Only KDE's desktop style needs QtWidgets and only the file transfer portal needs
# QtDBus, so the Windows and macOS builds never link them
if(LINUX)
    find_package(Qt6 6.11 REQUIRED COMPONENTS DBus Widgets)
endif()

# The Breeze icons the Windows and macOS packages bundle are SVGs, which need QtSvg
if(APPLE)
    find_package(Qt6 6.11 REQUIRED COMPONENTS Svg)
endif()

qt_standard_project_setup(REQUIRES 6.11)

# Lay QML modules out by URI in the build tree, where qmllint and qmlls find them
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(Layout)
include(CompilerSettings)
include(PublicQtAbi)
include(Ncnn)
include(Model)

# The QML and icons stay in the Python package until the port replaces it
set(UPSKALE_PYTHON_UI ${CMAKE_CURRENT_SOURCE_DIR}/src/upskale/ui)

add_subdirectory(src/common)
add_subdirectory(src/views)
add_subdirectory(src/worker)
add_subdirectory(src/app)
