# Compiler settings shared by every Upskale target, which links upskale_options

add_library(upskale_options INTERFACE)

target_compile_features(upskale_options INTERFACE cxx_std_23)

# KDE's usual Qt strictness: explicit string encodings, no Qt keywords and no deprecated API
target_compile_definitions(upskale_options INTERFACE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    QT_NO_CAST_FROM_BYTEARRAY
    QT_NO_URL_CAST_FROM_STRING
    QT_NO_KEYWORDS
    QT_NO_FOREACH
    QT_NO_CONTEXTLESS_CONNECT
    QT_NO_NARROWING_CONVERSIONS_IN_CONNECT
    QT_USE_QSTRINGBUILDER
    QT_DISABLE_DEPRECATED_UP_TO=0x060B00
)

option(UPSKALE_WERROR "Treat compiler warnings as errors" OFF)

if(MSVC)
    target_compile_options(upskale_options INTERFACE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    if(UPSKALE_WERROR)
        target_compile_options(upskale_options INTERFACE /WX)
    endif()
else()
    target_compile_options(upskale_options INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wnon-virtual-dtor
        -Woverloaded-virtual
    )
    if(UPSKALE_WERROR)
        target_compile_options(upskale_options INTERFACE -Werror)
    endif()
endif()
