# Path to the sblib repository (software-arm-lib) for the CMake build of the apps.
# Include it before project(). SB_PATH_TO_SBLIB_REPO defaults to the submodule software-arm-lib of
# this repository; a relative path is relative to the directory of the app. Without a toolchain
# file the generic toolchain file of the same sblib repository is used.

include_guard(GLOBAL)

set(SB_PATH_TO_SBLIB_REPO "${CMAKE_CURRENT_LIST_DIR}/../software-arm-lib"
    CACHE PATH "Path to the sblib repository")
get_filename_component(SBLIB_REPO "${SB_PATH_TO_SBLIB_REPO}"
    ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT EXISTS "${SBLIB_REPO}/sblib" OR NOT EXISTS "${SBLIB_REPO}/lpc11xx")
    message(FATAL_ERROR "No sblib with lpc11xx in ${SBLIB_REPO}. Run git submodule update --init "
                        "or set SB_PATH_TO_SBLIB_REPO to the sblib repository.")
endif()
set(SBLIB_PATH "${SBLIB_REPO}/sblib")
set(SBLPC_DIR "${SBLIB_REPO}/vendor/CMSIS_CORE_LPC11xx")

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${SBLIB_REPO}/cmake/toolchains/arm-none-eabi.cmake")
endif()
