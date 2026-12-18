# Code shared by the desktop app and the inference worker

qt_add_library(upskale_common STATIC
    paths.cpp
    paths.hpp
)

target_include_directories(upskale_common PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(upskale_common
    PUBLIC Qt6::Core
    PRIVATE upskale_options
)
