cmake_minimum_required(VERSION 3.28)

project(ft12 LANGUAGES CXX VERSION 0.02)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SB_PATH_TO_SBLIB_REPO "../../../software-arm-lib" CACHE PATH "Path to the sblib repository (e.g. /home/user/sblib).
 This is used to set SBLIB_PATH and SBLPC_DIR based on the expected structure of the sblib repository.")

set(SBLPC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/${SB_PATH_TO_SBLIB_REPO}/vendor/CMSIS_CORE_LPC11xx CACHE PATH "Path to the 'CMSIS_CORE_LPC11xx' directory")
set(SBLIB_PATH "${CMAKE_SOURCE_DIR}/${SB_PATH_TO_SBLIB_REPO}/sblib" CACHE PATH "Path to the sblib")
set(SB_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../common" CACHE PATH "Path to the incubation 'common' directory")

# Toolchain file is set in CMakePresets.json or on command line
if(CMAKE_CROSSCOMPILING AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    message(FATAL_ERROR "Cross-compiling but CMAKE_TOOLCHAIN_FILE not set. Set in CMakePresets.json or configure with -DCMAKE_TOOLCHAIN_FILE=<path to>/arm-none-eabi_mcuxpresso.cmake")
endif()
if(CMAKE_CROSSCOMPILING AND DEFINED CMAKE_TOOLCHAIN_FILE AND NOT EXISTS "${CMAKE_TOOLCHAIN_FILE}")
    message(FATAL_ERROR "Toolchain file does not exist: ${CMAKE_TOOLCHAIN_FILE}")
endif()

set(TARGET_ARM ${PROJECT_NAME}_arm)


if (NOT EXISTS "${SBLIB_PATH}")
    message(FATAL_ERROR "sblib project not found. Check setting of SBLIB_PATH (${SBLIB_PATH})")
endif()
if (NOT EXISTS "${SBLPC_DIR}")
    message(FATAL_ERROR "CMSIS_CORE_LPC11xx project not found. Check setting of SBLPC_DIR (${SBLPC_DIR})")
endif()
if (NOT EXISTS "${SB_COMMON_DIR}/lpc11xx")
    message(FATAL_ERROR "common directory not found. Check setting of SB_COMMON_DIR (${SB_COMMON_DIR})")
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
# Own start-up code and linker script, MCUXpresso uses src/cr_startup_lpc11xx.cpp instead
include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)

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
        ${CORE_DEFINES}
        $<$<CONFIG:Debug>:${DEBUG_DEFINES}>
    )
    target_compile_options(${TARGET_ARM} PRIVATE
        $<$<CONFIG:Debug>: -O0>
        $<$<CONFIG:Release>: -Os>
    )

    # Linker script, .map, .hex, .bin and CRP check (flash 0x0..0xF000, last 4 KB sector = UserEeprom)
    sb_lpc11xx_firmware(${TARGET_ARM} 0xF000)

    # Create a second copy of the binary with the name expected by the BootloaderUpdater (bootloader.bin)
    add_custom_command(TARGET ${TARGET_ARM} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${TARGET_ARM}> $<TARGET_FILE_DIR:${TARGET_ARM}>/bootloader.bin
    )
else()
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()
