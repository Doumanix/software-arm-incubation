cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and, for LPC1115, the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(RTR_lcd_voc_rh_sensor-bcu1 LANGUAGES C CXX VERSION 1.11)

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
if(NOT EXISTS "${SBLIB_PATH}/../u8glib/CMakeLists.txt")
    message(FATAL_ERROR "u8glib with CMakeLists.txt not found in the sblib repository. Check setting of SBLIB_PATH "
                        "(${SBLIB_PATH})")
endif()
if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)
add_subdirectory(${SBLIB_PATH}/../u8glib u8glib_arm)

# Build options
option(RTR_BUILD_FLASHSTART "Additionally build the Flashstart variant for use with the Selfbus bootloader" ON)
set(RTR_FLASHSTART_ADDRESS "0x3000" CACHE STRING "Application start address when used with the Selfbus bootloader")
# Code ends below the MemMapper area (256 bytes from 0xEE00, src/app_main.cpp and UF_BASE_ADDRESS in inc/params.h),
# like the MCUXpresso project (--defsym=SB_FLASH_END in its .cproject); the last flash sector (4 KB from 0xF000)
# holds the sblib UserEeprom.
set(RTR_FLASH_END "0xEE00" CACHE STRING "End of the flash area usable for code (start of the MemMapper area)")
set(RTR_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in src/app_main.cpp)")

set(RTR_LCD_VOC_RH_SENSOR_BCU1_SRC
    inc/app_rtr.h
    inc/config.h
    inc/inputs.h
    inc/knxprodHeader.h
    inc/lcd.h
    inc/params.h
    inc/pwm.h
    inc/sensors.h
    src/app_main.cpp
    src/app_rtr.cpp
    src/inputs.cpp
    src/lcd.cpp
    src/pwm.cpp
    src/sensors.cpp
)

# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SBLIB_PATH}/../lpc11xx/lpc11xx_firmware.cmake)

# Firmware as the configurations Debug, Release and Flashstart 0x3000 Release of the MCUXpresso project (no further
# variants, sb_lpc11xx_add_app_variant() in lpc11xx/lpc11xx_firmware.cmake): standalone from 0x0, Debug and Release
# (target RTR_lcd_voc_rh_sensor-bcu1_all), and with RTR_BUILD_FLASHSTART for the Selfbus bootloader from
# RTR_FLASHSTART_ADDRESS, Release only (target RTR_lcd_voc_rh_sensor-bcu1_flashstart).
# As the MCUXpresso Debug configuration, Debug links the Release builds of sblib and u8glib. It also links the Release
# build of CMSIS_CORE_LPC11xx, which MCUXpresso compiles with -Os in Debug and Release alike.
set(RTR_ARGS
    FLASH_END ${RTR_FLASH_END}
    VERSION ${RTR_SW_VERSION}
    SOURCES ${RTR_LCD_VOC_RH_SENSOR_BCU1_SRC}
    # include order as in the MCUXpresso project
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
        ${SBLIB_PATH}/../u8glib/inc
    DEFINES
        __USE_CMSIS=CMSIS_CORE_LPC11xx
        __LPC11XX__
        __LPC11XX_GNAXBOARD__
        __NEWLIB__
        CORE_M0
        CPP_USE_HEAP
        $<$<CONFIG:Debug>:DEBUG>
        $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm u8glib_arm
)
sb_lpc11xx_add_app_variant("" ${RTR_ARGS} RELEASE_LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm u8glib_arm)
if(RTR_BUILD_FLASHSTART)
    sb_lpc11xx_add_app_variant("" ${RTR_ARGS} FLASH_START ${RTR_FLASHSTART_ADDRESS})
endif()
