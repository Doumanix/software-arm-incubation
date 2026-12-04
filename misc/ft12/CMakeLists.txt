cmake_minimum_required(VERSION 3.28)

project(ft12 LANGUAGES CXX VERSION 0.02)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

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

# Toolchain file is set in CMakePresets.json or on command line
if(CMAKE_CROSSCOMPILING AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    message(FATAL_ERROR "Cross-compiling but CMAKE_TOOLCHAIN_FILE not set. Set in CMakePresets.json or configure with -DCMAKE_TOOLCHAIN_FILE=<path to>/arm-none-eabi_mcuxpresso.cmake")
endif()
if(CMAKE_CROSSCOMPILING AND DEFINED CMAKE_TOOLCHAIN_FILE AND NOT EXISTS "${CMAKE_TOOLCHAIN_FILE}")
    message(FATAL_ERROR "Toolchain file does not exist: ${CMAKE_TOOLCHAIN_FILE}")
endif()

# cEMI instead of EMI1/EMI2 at the FT1.2 interface, with L_Data_Extended frames (APDU up to 244 octets in a FT1.2 frame
# of length 255). The sblib then receives APDUs up to 254 octets. Off: the image ft12_arm is unchanged.
option(FT12_CEMI "cEMI at the FT1.2 interface with extended frames (image ft12_cemi_arm)" OFF)
if(FT12_CEMI)
    # Normal variable, it hides the cache entry of the sblib (policy CMP0126), so switching off restores 15
    set(SBLIB_MAX_APDU_LENGTH 254)
    set(TARGET_ARM ${PROJECT_NAME}_cemi_arm)
else()
    set(TARGET_ARM ${PROJECT_NAME}_arm)
endif()


if (NOT EXISTS "${SBLIB_PATH}")
    message(FATAL_ERROR "sblib project not found. Check setting of SBLIB_PATH (${SBLIB_PATH})")
endif()
if (NOT EXISTS "${SBLPC_DIR}")
    message(FATAL_ERROR "CMSIS_CORE_LPC11xx project not found. Check setting of SBLPC_DIR (${SBLPC_DIR})")
endif()
if (NOT EXISTS "${SBLIB_PATH}/../lpc11xx")
    message(FATAL_ERROR "lpc11xx not found in the sblib repository. Check setting of SBLIB_PATH (${SBLIB_PATH})")
endif()


add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)

# common compile options for all targets and builds
add_compile_options(
    -Wall -Wlogical-op -Woverloaded-virtual -Wextra -pedantic
    -Wshadow -Wpointer-arith -Wwrite-strings -Wunreachable-code
    -Wno-unused-parameter -Wctor-dtor-privacy
    -Wmissing-include-dirs -Wshadow=local -Wdouble-promotion
    -Wformat=2 -Wno-missing-field-initializers
    -Wswitch-default -Wfloat-equal -Wundef
    -Wstrict-null-sentinel -Wsign-promo
    -Wredundant-decls
    -Wcast-qual
    # todo enable warnings, after they are fixed in the sblib    
    #-Wconversion -Wold-style-cast -Wsign-conversion -Weffc++
    # todo enable warnings, and fix in bootloader
    #-Wcast-align
    -g3
)

include(ft12.cmake)
# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SBLIB_PATH}/../lpc11xx/lpc11xx_firmware.cmake)

# definitions for all targets and builds
add_compile_definitions(
    __USE_CMSIS=CMSIS_CORE_LPC11xx
    __LPC11XX__
    __NEWLIB__
    CORE_M0
    $<$<CONFIG:Debug>:DEBUG>
)

# Check if cross-compiling for ARM target
if(CMAKE_CROSSCOMPILING)
    message(NOTICE "Compiling ${PROJECT_NAME} for ARM architecture.")
    add_executable(${TARGET_ARM} ${FT12_SRC})
    target_link_libraries(${TARGET_ARM} PUBLIC CMSIS_CORE_LPC11xx_arm) # add CMSIS_CORE_LPC11xx_arm library
    target_link_libraries(${TARGET_ARM} PUBLIC sblib_arm)              # add sblib library
    target_include_directories(${TARGET_ARM} PUBLIC ${SBLPC_DIR}/inc)  # add CMSIS_CORE_LPC11xx include directory
    target_include_directories(${TARGET_ARM} PUBLIC ${SBLIB_PATH}/inc) # add sblib include directory
    target_compile_definitions(${TARGET_ARM} PRIVATE
        $<$<BOOL:${FT12_CEMI}>:FT12_CEMI>
        ${CORE_DEFINES}
        $<$<CONFIG:Debug>:${DEBUG_DEFINES}>
    )
    target_compile_options(${TARGET_ARM} PRIVATE
        $<$<CONFIG:Debug>: -O0>
        $<$<CONFIG:Release>: -Os>
    )

    # Linker script, .map, .hex, .bin and CRP check (flash 0x0..0xF000, last 4 KB sector = UserEeprom)
    sb_lpc11xx_firmware(${TARGET_ARM} 0xF000)
else()
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()
