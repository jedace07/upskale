# Prints the release version, the project version plus UPSKALE_VERSION_SUFFIX, which
# CI tags releases with. Run it with cmake -P, which needs no configured build

file(READ "${CMAKE_CURRENT_LIST_DIR}/../CMakeLists.txt" text)

string(REGEX MATCH "project\\(Upskale[ \t\r\n]+VERSION[ \t\r\n]+([0-9.]+)" match "${text}")
set(version "${CMAKE_MATCH_1}")
string(REGEX MATCH "set\\(UPSKALE_VERSION_SUFFIX \"([^\"]*)\"\\)" match "${text}")
if(NOT version OR NOT match)
    message(FATAL_ERROR "CMakeLists.txt does not declare the project version and its suffix")
endif()

# message() writes to stderr, so echo the version to stdout for the shell to capture
execute_process(COMMAND "${CMAKE_COMMAND}" -E echo "${version}${CMAKE_MATCH_1}")
