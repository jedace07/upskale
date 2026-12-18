# The default enhancement model. Every build ships it, so the app never downloads it:
# configuring fetches the pinned files once, or copies them from UPSKALE_MODEL_SOURCE_DIR
# for offline builds such as Flatpak's, and checks their SHA-256 either way

set(UPSKALE_MODEL_NAME realesr-general-x4v3)
set(UPSKALE_MODEL_SCALE 4)
set(UPSKALE_MODEL_URL
    https://raw.githubusercontent.com/upscayl/custom-models/500e6a0e8d60b1bf89c685391ef464f3b909b786/models
)
set(UPSKALE_MODEL_PARAM_FILE RealESRGAN_General_x4_v3.param)
set(UPSKALE_MODEL_PARAM_SHA256 22174924330297357434ad21ed0af7f4b820008d2a502b492754d130d4142714)
set(UPSKALE_MODEL_PARAM_SIZE 5019)
set(UPSKALE_MODEL_WEIGHTS_FILE RealESRGAN_General_x4_v3.bin)
set(UPSKALE_MODEL_WEIGHTS_SHA256 85ee266b632a765a725425ba6a5620c088c8aa2939a03063b2d83b3462724cc1)
set(UPSKALE_MODEL_WEIGHTS_SIZE 2435272)

set(UPSKALE_MODEL_SOURCE_DIR "" CACHE PATH "Folder holding the model's upstream files, for offline builds")

# Versioned by the weights digest, so a new model never reuses an old file name
string(SUBSTRING ${UPSKALE_MODEL_WEIGHTS_SHA256} 0 12 UPSKALE_MODEL_DIGEST)
set(UPSKALE_MODEL_STEM ${UPSKALE_MODEL_NAME}-${UPSKALE_MODEL_DIGEST})

# The build tree mirrors the install layout, so the worker finds the model there too
set(UPSKALE_MODEL_DIR ${UPSKALE_BUILD_MODELDIR})

# Downloads create it themselves, copies from UPSKALE_MODEL_SOURCE_DIR do not
file(MAKE_DIRECTORY ${UPSKALE_MODEL_DIR})

function(_upskale_fetch_model_file upstream destination sha256)
    set(target ${UPSKALE_MODEL_DIR}/${destination})
    if(EXISTS ${target})
        file(SHA256 ${target} actual)
        if(actual STREQUAL sha256)
            return()
        endif()
    endif()

    if(UPSKALE_MODEL_SOURCE_DIR)
        file(COPY_FILE ${UPSKALE_MODEL_SOURCE_DIR}/${upstream} ${target})
    else()
        message(STATUS "Downloading ${upstream}")
        file(DOWNLOAD ${UPSKALE_MODEL_URL}/${upstream} ${target} TLS_VERIFY ON STATUS status)
        list(GET status 0 code)
        if(NOT code EQUAL 0)
            file(REMOVE ${target})
            message(FATAL_ERROR "Could not download ${upstream}: ${status}")
        endif()
    endif()

    file(SHA256 ${target} actual)
    if(NOT actual STREQUAL sha256)
        file(REMOVE ${target})
        message(FATAL_ERROR "${upstream} has SHA-256 ${actual}, expected ${sha256}")
    endif()
endfunction()

_upskale_fetch_model_file(${UPSKALE_MODEL_PARAM_FILE} ${UPSKALE_MODEL_STEM}.param ${UPSKALE_MODEL_PARAM_SHA256})
_upskale_fetch_model_file(${UPSKALE_MODEL_WEIGHTS_FILE} ${UPSKALE_MODEL_STEM}.bin ${UPSKALE_MODEL_WEIGHTS_SHA256})

# The model's license travels with it
configure_file(${PROJECT_SOURCE_DIR}/src/upskale/licenses/Real-ESRGAN.txt ${UPSKALE_MODEL_DIR}/${UPSKALE_MODEL_STEM}.license.txt COPYONLY)

install(FILES
    ${UPSKALE_MODEL_DIR}/${UPSKALE_MODEL_STEM}.param
    ${UPSKALE_MODEL_DIR}/${UPSKALE_MODEL_STEM}.bin
    ${UPSKALE_MODEL_DIR}/${UPSKALE_MODEL_STEM}.license.txt
    DESTINATION ${UPSKALE_INSTALL_MODELDIR}
)
