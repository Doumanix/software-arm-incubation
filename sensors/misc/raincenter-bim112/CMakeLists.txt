cmake_minimum_required(VERSION 3.28)

project(raincenter-bim112 LANGUAGES C CXX VERSION 0.41)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Path to the sblib repository. Relative paths are relative to this directory.
set(SB_PATH_TO_SBLIB_REPO "../../../software-arm-lib" CACHE PATH "Path to the sblib repository (e.g. /home/user/sblib).
 This is used to set SBLIB_PATH and SBLPC_DIR based on the expected structure of the sblib repository.")
if(IS_ABSOLUTE "${SB_PATH_TO_SBLIB_REPO}")
    set(_sblib_repo "${SB_PATH_TO_SBLIB_REPO}")
else()
    set(_sblib_repo "${CMAKE_CURRENT_SOURCE_DIR}/${SB_PATH_TO_SBLIB_REPO}")
endif()
set(SBLPC_DIR "${_sblib_repo}/vendor/CMSIS_CORE_LPC11xx" CACHE PATH "Path to the 'CMSIS_CORE_LPC11xx' directory")
set(SBLIB_PATH "${_sblib_repo}/sblib" CACHE PATH "Path to the sblib")
set(SB_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../common" CACHE PATH "Path to the incubation 'common' directory")

# Toolchain file is set in CMakePresets.json or on command line
if(CMAKE_CROSSCOMPILING AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    message(FATAL_ERROR "Cross-compiling but CMAKE_TOOLCHAIN_FILE not set. Set in CMakePresets.json or configure with -DCMAKE_TOOLCHAIN_FILE=<path to>/arm-none-eabi_mcuxpresso.cmake")
endif()
if(CMAKE_CROSSCOMPILING AND DEFINED CMAKE_TOOLCHAIN_FILE AND NOT EXISTS "${CMAKE_TOOLCHAIN_FILE}")
    message(FATAL_ERROR "Toolchain file does not exist: ${CMAKE_TOOLCHAIN_FILE}")
endif()
if(NOT EXISTS "${SBLIB_PATH}")
    message(FATAL_ERROR "sblib project not found. Check setting of SB_PATH_TO_SBLIB_REPO/SBLIB_PATH (${SBLIB_PATH})")
endif()
if(NOT EXISTS "${SBLPC_DIR}")
    message(FATAL_ERROR "CMSIS_CORE_LPC11xx project not found. Check setting of SBLPC_DIR (${SBLPC_DIR})")
endif()
if(NOT EXISTS "${SB_COMMON_DIR}/lpc11xx")
    message(FATAL_ERROR "common directory not found. Check setting of SB_COMMON_DIR (${SB_COMMON_DIR})")
endif()
if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)

# Build options
option(RAINCENTER_BUILD_FLASHSTART "Additionally build the Flashstart variants for use with the Selfbus bootloader" ON)
set(RAINCENTER_FLASHSTART_ADDRESS "0x3000" CACHE STRING "Application start address when used with the Selfbus bootloader")
# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project (MFlash64 = 0xF000)
set(RAINCENTER_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(RAINCENTER_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(raincenter-bim112.cmake)
# Own start-up code and linker script (MCUXpresso: same start-up code via src/lpc11xx in Release,
# NXP start-up code src/cr_startup_lpc11xx.cpp and src/cr_cpp_config.cpp in Debug)
include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)

# definitions for all variants (as in the MCUXpresso build configurations)
set(RAINCENTER_COMMON_DEFINES
    __USE_CMSIS=CMSIS_CORE_LPC11xx
    __LPC11XX__
    __NEWLIB__
    CORE_M0
    $<$<CONFIG:Debug>:DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

# Build variants of the MCUXpresso project (name = configuration name without Debug/Release)
#   TS_ARM/4TE: controller
#   Format: "<name>|<flashstart>|<define>,<define>,..."
#   <flashstart>: FS = also as Flashstart variant with the arguments RAINCENTER_FLASHSTART_<name>, - = standalone only
# Release in MCUXpresso only for TS_ARM; CMake builds every standalone variant in Debug and Release.
set(RAINCENTER_VARIANTS
    "TS_ARM|FS|TS_ARM"
    "4TE|FS|TE4"
)
# Flashstart variants as the MCUXpresso configurations (sb_lpc11xx_add_app_variant() arguments):
#   TS_ARM: "Flashstart 0x3000 Release TS_ARM" and "Flashstart 0x3000 Debug TS_ARM", Debug with -Os, CPP_USE_HEAP
#           (RAINCENTER_FLASHSTART_DEFINES_TS_ARM) and the Release build of sblib
#   4TE:    "Flashstart 0x3000 Debug 4TE" only, Debug with the Release builds of sblib and CMSIS_CORE_LPC11xx
set(RAINCENTER_FLASHSTART_TS_ARM CONFIGURATIONS Debug Release DEBUG_OPTIMIZATION -Os RELEASE_LIBRARIES sblib_arm)
# Definitions of a Flashstart variant in addition to the common ones: "Flashstart 0x3000 Debug TS_ARM"
# also defines CPP_USE_HEAP
set(RAINCENTER_FLASHSTART_DEFINES_TS_ARM $<$<CONFIG:Debug>:CPP_USE_HEAP>)
set(RAINCENTER_FLASHSTART_4TE CONFIGURATIONS Debug RELEASE_LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm)

# One firmware target per variant with the names of the MCUXpresso artifacts (sb_lpc11xx_add_app_variant() in
# common/lpc11xx/lpc11xx_firmware.cmake): standalone from 0x0, Debug and Release (target raincenter-bim112_all), and with
# RAINCENTER_BUILD_FLASHSTART for the Selfbus bootloader from RAINCENTER_FLASHSTART_ADDRESS, Release in
# raincenter-bim112_flashstart and Debug in raincenter-bim112_flashstart_debug.
# As in MCUXpresso, the standalone Debug images do not fit in flash: the workflow build-arm-all builds Release and the
# Flashstart variants in Debug (preset debug-flashstart-arm), the standalone Debug targets stay (preset debug-arm)
foreach(variant ${RAINCENTER_VARIANTS})
    string(REPLACE "|" ";" _parts "${variant}")
    string(REPLACE "," ";" _parts "${_parts}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _flashstart)
    list(REMOVE_AT _parts 0 1)
    set(_defines ${RAINCENTER_COMMON_DEFINES} ${_parts})
    set(_args
        FLASH_END ${RAINCENTER_FLASH_END}
        VERSION ${RAINCENTER_SW_VERSION}
        SOURCES ${RAINCENTER_BIM112_SRC}
        # include order as in the MCUXpresso project
        INCLUDE_DIRECTORIES
            ${CMAKE_CURRENT_SOURCE_DIR}/inc
            ${SBLIB_PATH}/inc
            ${SBLPC_DIR}/inc
        LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
    )
    sb_lpc11xx_add_app_variant(${_name} ${_args} DEFINES ${_defines})
    if(RAINCENTER_BUILD_FLASHSTART AND _flashstart STREQUAL "FS")
        sb_lpc11xx_add_app_variant(${_name} ${_args} FLASH_START ${RAINCENTER_FLASHSTART_ADDRESS}
            ${RAINCENTER_FLASHSTART_${_name}} DEFINES ${_defines} ${RAINCENTER_FLASHSTART_DEFINES_${_name}})
    endif()
endforeach()
