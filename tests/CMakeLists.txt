# Unit and smoke tests run through CTest

find_package(Qt6 6.12 REQUIRED COMPONENTS Test)

qt_add_executable(upskale_common_test common_test.cpp)
target_link_libraries(upskale_common_test PRIVATE
    upskale_options
    upskale_common
    Qt6::Test
)
add_test(NAME common COMMAND upskale_common_test)

qt_add_executable(upskale_smoke_test smoke_test.cpp)
target_compile_definitions(upskale_smoke_test PRIVATE
    UPSKALE_TEST_DEFAULT_BIN_DIR="${UPSKALE_BUILD_BINDIR}"
)
target_link_libraries(upskale_smoke_test PRIVATE
    upskale_options
    upskale_common
    Qt6::Gui
    Qt6::Test
)
add_test(NAME smoke COMMAND upskale_smoke_test)
