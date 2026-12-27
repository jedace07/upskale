cmake_minimum_required(VERSION 3.28)

project(Upskale
    VERSION 0.1.0
    DESCRIPTION "A Kirigami image upscaler powered by ncnn"
    HOMEPAGE_URL "https://github.com/jedace07/upskale"
    LANGUAGES CXX
)

if(NOT LINUX)
    message(FATAL_ERROR "Upskale targets Linux")
endif()

# Upskale's own targets ask for C++23 through upskale_options, so dependencies built
# from source, such as ncnn, keep the standard they were written for
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Released as the project version plus this pre-release suffix, such as -beta.1, which
# packages and release tags use as the full version
set(UPSKALE_VERSION_SUFFIX "")
set(UPSKALE_VERSION ${PROJECT_VERSION}${UPSKALE_VERSION_SUFFIX})

find_package(Qt6 6.12 REQUIRED COMPONENTS Core DBus Gui Qml Quick QuickControls2 Widgets)

qt_standard_project_setup(REQUIRES 6.12)

# Lay QML modules out by URI in the build tree, where qmllint and qmlls find them
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(Layout)
include(CompilerSettings)
include(PublicQtAbi)
include(Ncnn)
include(Model)

add_subdirectory(src/common)
add_subdirectory(src/worker)
add_subdirectory(src/app)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
