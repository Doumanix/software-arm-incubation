cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and, for LPC1115, the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(rol-jal-bcu1 LANGUAGES C CXX VERSION 1.10)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(SB_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../common" CACHE PATH "Path to the incubation 'common' directory")
if(NOT EXISTS "${SBLIB_PATH}")
    message(FATAL_ERROR "sblib project not found. Check setting of SB_PATH_TO_SBLIB_REPO/SBLIB_PATH (${SBLIB_PATH})")
endif()
if(NOT EXISTS "${SBLPC_DIR}")
    message(FATAL_ERROR "CMSIS_CORE_LPC11xx project not found. Check setting of SBLPC_DIR (${SBLPC_DIR})")
endif()
if(NOT EXISTS "${SB_COMMON_DIR}/hand-actuation")
    message(FATAL_ERROR "common directory not found. Check setting of SB_COMMON_DIR (${SB_COMMON_DIR})")
endif()
if(NOT EXISTS "${SBLIB_PATH}/../lpc11xx")
    message(FATAL_ERROR "lpc11xx not found in the sblib repository. Check setting of SBLIB_PATH (${SBLIB_PATH})")
endif()
if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project (MFlash64 = 0xF000)
set(ROL_JAL_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(ROL_JAL_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(rol-jal-bcu1.cmake)
# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SBLIB_PATH}/../lpc11xx/lpc11xx_firmware.cmake)

set(_common_sources "")
foreach(src ${ROL_JAL_BCU1_COMMON_SRC})
    list(APPEND _common_sources "${SB_COMMON_DIR}/${src}")
endforeach()

# Firmware as the Debug and Release configurations of the MCUXpresso project (no further variants),
# target rol-jal-bcu1 and rol-jal-bcu1_all, artifacts rol-jal-bcu1_v<version>.axf (+ .map, .hex, .bin)
sb_lpc11xx_add_app_variant(""
    FLASH_END ${ROL_JAL_FLASH_END}
    VERSION ${ROL_JAL_SW_VERSION}
    SOURCES ${ROL_JAL_BCU1_SRC} ${_common_sources}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SB_COMMON_DIR}/hand-actuation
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
