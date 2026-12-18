# Run by upskale_check_public_qt_abi() after linking, with BINARY and OBJDUMP set

execute_process(
    COMMAND ${OBJDUMP} --dynamic-syms ${BINARY}
    OUTPUT_VARIABLE symbols
    ERROR_VARIABLE errors
    RESULT_VARIABLE result
)

if(NOT result EQUAL 0)
    message(FATAL_ERROR "objdump could not read ${BINARY}: ${errors}")
endif()

# Qt gives every private symbol this version tag
string(REGEX MATCHALL "[^\n]*Qt_6_PRIVATE_API[^\n]*" private_symbols "${symbols}")

if(private_symbols)
    list(JOIN private_symbols "\n" listing)

    # Removing the binary makes the next build link and check it again
    file(REMOVE ${BINARY})
    message(FATAL_ERROR
        "${BINARY} uses Qt private API, which breaks on every Qt patch release of the runtime:\n"
        "${listing}"
    )
endif()
