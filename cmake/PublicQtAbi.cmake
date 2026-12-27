# Guards against Qt's private API, whose symbols only exist in the exact Qt patch
# release a binary was built against. The app runs on the KDE runtime's Qt, so a
# private symbol breaks the installed app on every runtime patch update

# QML compiled ahead of time to C++ and Qt 6.12's AOT lookup validation call Qt's
# private functions, so a QML module is compiled to bytecode without AOT validation
# and stays on the public ABI
function(upskale_public_qml target)
    set_target_properties(${target} PROPERTIES
        QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode;--no-aot-validation"
    )
endfunction()

function(upskale_check_public_qt_abi target)
    if(NOT CMAKE_OBJDUMP)
        message(WARNING "objdump was not found, so ${target} is not checked for Qt private API")
        return()
    endif()

    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            -DBINARY=$<TARGET_FILE:${target}>
            -DOBJDUMP=${CMAKE_OBJDUMP}
            -P ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckPublicQtAbi.cmake
        COMMENT "Checking ${target} for Qt private API"
        VERBATIM
    )
endfunction()
