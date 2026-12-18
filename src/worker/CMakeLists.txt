# The inference worker, which the app runs as a separate process

configure_file(model_info.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/model_info.hpp @ONLY)

qt_add_executable(upskale-worker
    main.cpp
    engine.cpp
    engine.hpp
    exif.cpp
    exif.hpp
    imaging.cpp
    imaging.hpp
    models.cpp
    models.hpp
    resample.cpp
    resample.hpp
)

target_include_directories(upskale-worker PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(upskale-worker PRIVATE
    upskale_options
    upskale_common
    Qt6::Core
    Qt6::Gui
    ncnn
)

upskale_check_public_qt_abi(upskale-worker)

install(TARGETS upskale-worker RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
