# ncnn for the worker. An installed ncnn wins, such as the Flatpak's ncnn module, and
# otherwise the pinned release is built from source with Vulkan, which needs network
# access the first time. The Windows and macOS packages build it from source too, so
# every platform runs the same ncnn with the same options

set(UPSKALE_NCNN_VERSION 20261020)
set(UPSKALE_NCNN_SHA256 699d9acc67489eee0993a551ca1ebc247bbf0f4e33babe1dec810e6a9a52b988)

option(UPSKALE_FETCH_NCNN "Always build the pinned ncnn release instead of using an installed one" OFF)

if(NOT UPSKALE_FETCH_NCNN)
    find_package(ncnn CONFIG QUIET)
endif()

if(ncnn_FOUND)
    message(STATUS "Using the installed ncnn from ${ncnn_DIR}")
    return()
endif()

message(STATUS "Building ncnn ${UPSKALE_NCNN_VERSION} from source")

# Without this ncnn takes its version from the build date
set(NCNN_VERSION ${UPSKALE_NCNN_VERSION})

# A static library with Vulkan and nothing else; simplevk loads the Vulkan driver at runtime
set(NCNN_VULKAN ON CACHE BOOL "" FORCE)
set(NCNN_SIMPLEVK ON CACHE BOOL "" FORCE)
set(NCNN_SHARED_LIB OFF CACHE BOOL "" FORCE)
set(NCNN_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(NCNN_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(NCNN_BUILD_BENCHMARK OFF CACHE BOOL "" FORCE)
set(NCNN_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(NCNN_PYTHON OFF CACHE BOOL "" FORCE)

# Apple's compiler has no OpenMP runtime, so ncnn brings its own instead of running the
# CPU on one thread
if(APPLE)
    set(NCNN_SIMPLEOMP ON CACHE BOOL "" FORCE)
endif()

include(FetchContent)
FetchContent_Declare(ncnn
    URL https://github.com/Tencent/ncnn/releases/download/${UPSKALE_NCNN_VERSION}/ncnn-${UPSKALE_NCNN_VERSION}-full-source.zip
    URL_HASH SHA256=${UPSKALE_NCNN_SHA256}
    # Only the worker's dependencies get built, and ncnn's install rules stay out of ours
    EXCLUDE_FROM_ALL
    SYSTEM
)

# ncnn and its bundled glslang have no Qt code, and their warnings are not ours to fix
get_directory_property(_upskale_compile_options COMPILE_OPTIONS)
set(_upskale_automoc ${CMAKE_AUTOMOC})
set(CMAKE_AUTOMOC OFF)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/w> $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-w>)
FetchContent_MakeAvailable(ncnn)
set(CMAKE_AUTOMOC ${_upskale_automoc})
set_directory_properties(PROPERTIES COMPILE_OPTIONS "${_upskale_compile_options}")

# ncnn and the glslang it compiles shaders with are linked in, so their notices ship too
install(FILES ${ncnn_SOURCE_DIR}/LICENSE.txt DESTINATION ${UPSKALE_INSTALL_LICENSEDIR}/ncnn)
install(FILES ${ncnn_SOURCE_DIR}/glslang/LICENSE.txt DESTINATION ${UPSKALE_INSTALL_LICENSEDIR}/glslang)
install(DIRECTORY ${ncnn_SOURCE_DIR}/glslang/LICENSES/ DESTINATION ${UPSKALE_INSTALL_LICENSEDIR}/glslang)
