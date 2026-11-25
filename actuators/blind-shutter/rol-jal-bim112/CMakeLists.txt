cmake_minimum_required(VERSION 3.28)

project(rol-jal-bim112 LANGUAGES C CXX)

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

# Toolchain file is set on the command line
if(CMAKE_CROSSCOMPILING AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    message(FATAL_ERROR "Cross-compiling but CMAKE_TOOLCHAIN_FILE not set. Configure with -DCMAKE_TOOLCHAIN_FILE=<path to>/arm-none-eabi_mcuxpresso.cmake")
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
# Only the optimization follows MCUXpresso, where the Debug configurations link the Release build of sblib: with sblib -O0
# the Debug images do not fit into the flash, so sblib is built with -Os in Debug too. Unlike the Release sblib linked
# by the IDE, DEBUG stays defined here.
target_compile_options(sblib_arm PRIVATE $<$<CONFIG:Debug>:-Os>)

# Code ends below the bus fail storage (NonVolatileSetting 0xEE00-0xEFFF, src/app_main.cpp), like the MCUXpresso
# linker scripts in linkscripts/; the last flash sector (4 KB from 0xF000) holds the sblib UserEeprom.
set(APP_FLASH_END "0xEE00" CACHE STRING "End of the flash area usable for code (start of the bus fail storage)")

# Own start-up code and linker script, MCUXpresso uses src/cr_startup_lpc11xx.cpp and src/cr_cpp_config.cpp instead
include(${SBLIB_PATH}/../lpc11xx/lpc11xx_firmware.cmake)

# In MCUXpresso as linked folders src/app-common (common/hand-actuation) and src/bus_voltage
set(APP_SRC
    ${SB_COMMON_DIR}/hand-actuation/hand_actuation.cpp
    ${SB_COMMON_DIR}/hand-actuation/hand_actuation.h
    ${SB_COMMON_DIR}/bus_voltage/app_nov_settings.cpp
    ${SB_COMMON_DIR}/bus_voltage/app_nov_settings.h
    ${SB_COMMON_DIR}/bus_voltage/bus_voltage.cpp
    ${SB_COMMON_DIR}/bus_voltage/bus_voltage.h
    src/app-rol-jal.cpp
    src/app-rol-jal.h
    src/app_main.cpp
    src/app_main.h
    src/blind.cpp
    src/blind.h
    src/channel.cpp
    src/channel.h
    src/config.h
    src/shutter.cpp
    src/shutter.h
)

# Firmware variants of the standalone configurations of the MCUXpresso project (build variables channel_count, bus_fail,
# hand_actuation). CMake builds every variant as Debug and Release. The IDE has Debug only for 4ch_bf_ha and 8ch_bf, and
# only Release for 4ch_ha, so Debug 4ch_ha is an addition to the IDE. Format: "<name>|<define>,<define>,..."
set(APP_VARIANTS
    "4ch_bf_ha|CHANNEL_COUNT=4,BUSFAIL,HAND_ACTUATION"
    "4ch_ha|CHANNEL_COUNT=4,HAND_ACTUATION"
    "8ch_bf|CHANNEL_COUNT=8,BUSFAIL"
)
set(APP_TARGETS "")
foreach(variant ${APP_VARIANTS})
    string(REPLACE "|" ";" _parts "${variant}")
    string(REPLACE "," ";" _parts "${_parts}")
    list(GET _parts 0 _name)
    list(REMOVE_AT _parts 0)
    set(target "${PROJECT_NAME}_${_name}")
    add_executable(${target} ${APP_SRC})
    set_target_properties(${target} PROPERTIES SUFFIX ".axf")
    target_include_directories(${target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SB_COMMON_DIR}/hand-actuation
        ${SB_COMMON_DIR}/bus_voltage
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    )
    target_compile_definitions(${target} PRIVATE
        __USE_CMSIS=CMSIS_CORE_LPC11xx
        __LPC11XX__
        __NEWLIB__
        CORE_M0
        CPP_USE_HEAP
        ${_parts}
        $<$<CONFIG:Debug>:DEBUG>
        $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
    )
    target_compile_options(${target} PRIVATE
        $<$<CONFIG:Debug>:-O0>
        $<$<NOT:$<CONFIG:Debug>>:-Os>
    )
    target_link_libraries(${target} PRIVATE CMSIS_CORE_LPC11xx_arm sblib_arm)
    # Linker script, .map, .hex, .bin and CRP check
    sb_lpc11xx_firmware(${target} ${APP_FLASH_END})
    list(APPEND APP_TARGETS ${target})
endforeach()
add_custom_target(${PROJECT_NAME}_all DEPENDS ${APP_TARGETS})
