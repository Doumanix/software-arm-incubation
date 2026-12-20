cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and, for LPC1115, the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(out-cs-bim112 LANGUAGES C CXX VERSION 1.21)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT EXISTS "${SBLIB_PATH}")
    message(FATAL_ERROR "sblib project not found. Check setting of SB_PATH_TO_SBLIB_REPO/SBLIB_PATH (${SBLIB_PATH})")
endif()
if(NOT EXISTS "${SBLPC_DIR}")
    message(FATAL_ERROR "CMSIS_CORE_LPC11xx project not found. Check setting of SBLPC_DIR (${SBLPC_DIR})")
endif()
if(NOT EXISTS "${SBLIB_PATH}/../lpc11xx")
    message(FATAL_ERROR "lpc11xx not found in the sblib repository. Check setting of SBLIB_PATH (${SBLIB_PATH})")
endif()
if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)

# Build options
option(OUT_CS_BUILD_FLASHSTART "Additionally build the Flashstart variants for use with the Selfbus bootloader" ON)
set(OUT_CS_FLASHSTART_ADDRESS "0x3000" CACHE STRING "Application start address when used with the Selfbus bootloader")
# Code ends below the MemMapper area (1 KB from 0xEA00, src/app_main.cpp), like the MCUXpresso project
# (--defsym=SB_FLASH_END in its .cproject); the last flash sector (4 KB from 0xF000) holds the sblib UserEeprom.
set(OUT_CS_FLASH_END "0xEA00" CACHE STRING "End of the flash area usable for code (start of the MemMapper area)")
set(OUT_CS_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in src/app_main.cpp)")

set(OUT_CS_BIM112_SRC
    inc/AdcIsr.h
    inc/Appl.h
    inc/DebugFunc.h
    inc/ManualCtrl.h
    inc/MemMapperMod.h
    inc/RelSpi.h
    inc/Relay.h
    inc/app_main.h
    inc/com_objs.h
    inc/config.h
    inc/crc8.h
    src/AdcIsr.cpp
    src/Appl.cpp
    src/DebugFunc.cpp
    src/ManualCtrl.cpp
    src/MemMapperMod.cpp
    src/RelSpi.cpp
    src/Relay.cpp
    src/app_main.cpp
    src/crc8.cpp
)

# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SBLIB_PATH}/../lpc11xx/lpc11xx_firmware.cmake)

# Definitions for all variants (as in the MCUXpresso build configurations)
set(OUT_CS_COMMON_DEFINES
    __USE_CMSIS=CMSIS_CORE_LPC11xx
    __LPC11XX__
    __NEWLIB__
    CORE_M0
    CPP_USE_HEAP
    $<$<CONFIG:Debug>:DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

# Build variants of the MCUXpresso project (name = configuration name without Debug/Release and Flashstart 0x3000),
# format "<name>|<define>", the define selects the hardware (build variable "hardware" in MCUXpresso)
set(OUT_CS_VARIANTS
    "2Ch|HW_2CH"
    "2Ch_wo_CS|HW_2CH_WO_CS"
    "6Ch|HW_6CH"
    "8Ch_wo_CS|HW_8CH_WO_CS"
)

# One firmware target per variant with the names of the MCUXpresso artifacts (sb_lpc11xx_add_app_variant() in
# lpc11xx/lpc11xx_firmware.cmake): standalone from 0x0, Debug and Release (target out-cs-bim112_all), and with
# OUT_CS_BUILD_FLASHSTART for the Selfbus bootloader from OUT_CS_FLASHSTART_ADDRESS, Release only as in MCUXpresso
# (target out-cs-bim112_flashstart).
# As the MCUXpresso Debug configurations, Debug compiles the app with -Os and links the Release build of sblib. It also
# links the Release build of CMSIS_CORE_LPC11xx, which MCUXpresso compiles with -Os in Debug and Release alike.
foreach(variant ${OUT_CS_VARIANTS})
    string(REPLACE "|" ";" _parts "${variant}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _define)
    set(_args
        FLASH_END ${OUT_CS_FLASH_END}
        VERSION ${OUT_CS_SW_VERSION}
        SOURCES ${OUT_CS_BIM112_SRC}
        # include order as in the MCUXpresso project
        INCLUDE_DIRECTORIES
            ${CMAKE_CURRENT_SOURCE_DIR}/inc
            ${SBLPC_DIR}/inc
            ${SBLIB_PATH}/inc
        DEFINES ${OUT_CS_COMMON_DEFINES} ${_define}
        LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
    )
    sb_lpc11xx_add_app_variant(${_name} ${_args}
        DEBUG_OPTIMIZATION -Os RELEASE_LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm)
    if(OUT_CS_BUILD_FLASHSTART)
        sb_lpc11xx_add_app_variant(${_name} ${_args} FLASH_START ${OUT_CS_FLASHSTART_ADDRESS})
    endif()
endforeach()
