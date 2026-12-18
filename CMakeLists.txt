cmake_minimum_required(VERSION 3.28)

project(Upskale
    VERSION 0.1.0
    DESCRIPTION "A Qt Quick image upscaler powered by ncnn"
    HOMEPAGE_URL "https://github.com/jedace07/upskale"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.11 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

# Only KDE's desktop style needs QtWidgets, so the Windows and macOS builds never link it
if(LINUX)
    find_package(Qt6 6.11 REQUIRED COMPONENTS Widgets)
endif()

qt_standard_project_setup(REQUIRES 6.11)

# Lay QML modules out by URI in the build tree, where qmllint and qmlls find them
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(CompilerSettings)
include(PublicQtAbi)

# The QML and icons stay in the Python package until the port replaces it
set(UPSKALE_PYTHON_UI ${CMAKE_CURRENT_SOURCE_DIR}/src/upskale/ui)

add_subdirectory(src/common)
add_subdirectory(src/views)
add_subdirectory(src/app)
