cmake_minimum_required(VERSION 3.28)

project(MultiSensorAktor LANGUAGES C CXX VERSION 0.16)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Path to the sblib repository. Relative paths are relative to this directory.
set(SB_PATH_TO_SBLIB_REPO "../../software-arm-lib" CACHE PATH "Path to the sblib repository (e.g. /home/user/sblib).
 This is used to set SBLIB_PATH and SBLPC_DIR based on the expected structure of the sblib repository.")
if(IS_ABSOLUTE "${SB_PATH_TO_SBLIB_REPO}")
    set(_sblib_repo "${SB_PATH_TO_SBLIB_REPO}")
else()
    set(_sblib_repo "${CMAKE_CURRENT_SOURCE_DIR}/${SB_PATH_TO_SBLIB_REPO}")
endif()
set(SBLPC_DIR "${_sblib_repo}/vendor/CMSIS_CORE_LPC11xx" CACHE PATH "Path to the 'CMSIS_CORE_LPC11xx' directory")
set(SBLIB_PATH "${_sblib_repo}/sblib" CACHE PATH "Path to the sblib")
set(SB_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../common" CACHE PATH "Path to the incubation 'common' directory")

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

# Flash end and stack reserve as in linkscripts/MultiSensorAktor_mcux_*.ld of the MCUXpresso project:
# code up to 0xE000 (0xE000..0xEFFF MemMapper, see app_main.cpp, last sector UserEeprom), __StackSize = 0x400
set(MSA_FLASH_END "0xE000" CACHE STRING "End of the flash area usable for code (start of the MemMapper area)")
set(MSA_STACK_SIZE "0x400" CACHE STRING "Stack reserve, the heap stays below it")
set(MSA_FLASHSTART_ADDRESS "0x3000" CACHE STRING "Application start address when used with the Selfbus bootloader")
set(MSA_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(MultiSensorAktor.cmake)
# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)

# Firmware as the configurations Debug, Release (target MultiSensorAktor_all) and Flashstart 0x3000 Release
# (target MultiSensorAktor_flashstart) of the MCUXpresso project, artifacts
# MultiSensorAktor[_Flashstart_<address>]_v<version>.axf (+ .map, .hex, .bin).
# MCUXpresso links the configuration Debug with the Release builds of sblib and CMSIS_CORE_LPC11xx, CMake with the
# Debug builds, the Debug image then does not fit in flash: the workflow build-arm-all builds Release only,
# Debug stays a target (preset debug-arm)
set(_args
    FLASH_END ${MSA_FLASH_END}
    STACK_SIZE ${MSA_STACK_SIZE}
    VERSION ${MSA_SW_VERSION}
    SOURCES ${MULTISENSORAKTOR_SRC}
    # include order as in the MCUXpresso project
    INCLUDE_DIRECTORIES
        ${SBLPC_DIR}/inc
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
        ${SBLIB_PATH}/inc
    DEFINES
        __USE_CMSIS=CMSIS_CORE_LPC11xx
        __LPC11XX__
        __NEWLIB__
        CORE_M0
        CPP_USE_HEAP
        SS=0
        ARDUINO
        $<$<CONFIG:Debug>:DEBUG>
        $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)
sb_lpc11xx_add_app_variant("" ${_args})
sb_lpc11xx_add_app_variant("" ${_args} FLASH_START ${MSA_FLASHSTART_ADDRESS})
