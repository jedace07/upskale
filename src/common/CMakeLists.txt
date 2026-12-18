# Code shared by the desktop app and the inference worker

qt_add_library(upskale_common STATIC
    exif.cpp
    exif.hpp
    macos_sandbox.cpp
    macos_sandbox.hpp
    paths.cpp
    paths.hpp
    protocol.cpp
    protocol.hpp
)

target_include_directories(upskale_common PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(upskale_common
    PUBLIC Qt6::Core Qt6::Gui
    PRIVATE upskale_options
)

if(APPLE)
    target_link_libraries(upskale_common PRIVATE "-framework CoreFoundation")
endif()
