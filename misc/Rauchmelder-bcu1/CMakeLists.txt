cmake_minimum_required(VERSION 3.28)

project(Rauchmelder-bcu1 LANGUAGES C CXX VERSION 3.10)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# ISO C++17 as in MCUXpresso, see -std=c++17 below (takes effect once CMake knows the default standard of the compiler)
set(CMAKE_CXX_EXTENSIONS OFF)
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
    message(FATAL_ERROR "Cross-compiling but CMAKE_TOOLCHAIN_FILE not set. Set in CMakePresets.json or configure with -DCMAKE_TOOLCHAIN_FILE=<path to>/arm-none-eabi.cmake")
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

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project (MFlash64 = 0xF000)
set(RAUCHMELDER_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(RAUCHMELDER_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(Rauchmelder-bcu1.cmake)
# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)

set(_args
    FLASH_END ${RAUCHMELDER_FLASH_END}
    VERSION ${RAUCHMELDER_SW_VERSION}
    SOURCES ${RAUCHMELDER_BCU1_SRC}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    DEFINES
        __USE_CMSIS=CMSIS_CORE_LPC11xx
        __LPC11XX__
        __NEWLIB__
        CORE_M0
        CPP_USE_HEAP
        $<$<CONFIG:Debug>:DEBUG>
        $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)

# Firmware as the configurations of the MCUXpresso project (sb_lpc11xx_add_app_variant() in common/lpc11xx/lpc11xx_firmware.cmake):
#   Debug and Release: target Rauchmelder-bcu1 in Rauchmelder-bcu1_all, from 0x0
#   Flashstart 0x3000 Release: target Rauchmelder-bcu1_Flashstart_0x3000, built by the preset release-arm
#   Flashstart 0x7000 Debug: target Rauchmelder-bcu1_Flashstart_0x7000 in Rauchmelder-bcu1_flashstart_debug, built by the
#   preset debug-arm; linked with the Release builds of sblib and CMSIS_CORE_LPC11xx as in MCUXpresso (RELEASE_LIBRARIES)
# Artifacts <target>_v<version>.axf (+ .map, .hex, .bin)
sb_lpc11xx_add_app_variant("" ${_args})
sb_lpc11xx_add_app_variant("" ${_args} FLASH_START 0x3000)
sb_lpc11xx_add_app_variant("" ${_args} FLASH_START 0x7000 CONFIGURATIONS Debug
    RELEASE_LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm)

# As in MCUXpresso: ISO C++17 without GNU extensions, plain char signed in Release.
# -std is set directly: the toolchain file forces the compiler, so CMake does not know its default standard
# and ignores CXX_STANDARD/CXX_EXTENSIONS (the other targets get the GCC default gnu++17).
foreach(target Rauchmelder-bcu1 Rauchmelder-bcu1_Flashstart_0x3000 Rauchmelder-bcu1_Flashstart_0x7000)
    target_compile_options(${target} PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-std=c++17>
        $<$<NOT:$<CONFIG:Debug>>:-fsigned-char>
    )
endforeach()
