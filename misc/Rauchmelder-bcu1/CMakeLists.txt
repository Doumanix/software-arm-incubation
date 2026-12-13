cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/sblib_repo.cmake)

project(Rauchmelder-bcu1 LANGUAGES C CXX VERSION 3.10)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/lpc11xx_app.cmake)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project
# (MFlash64 = 0xF000)
set(RAUCHMELDER_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(RAUCHMELDER_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(Rauchmelder-bcu1.cmake)

set(_args
    FLASH_END ${RAUCHMELDER_FLASH_END}
    VERSION ${RAUCHMELDER_SW_VERSION}
    SOURCES ${RAUCHMELDER_BCU1_SRC}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    DEFINES
        ${SB_LPC11XX_APP_DEFINES}
        CPP_USE_HEAP
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)

# Firmware as the configurations of the MCUXpresso project (sb_lpc11xx_add_app_variant() in
# lpc11xx/lpc11xx_firmware.cmake):
#   Debug and Release: target Rauchmelder-bcu1 in Rauchmelder-bcu1_all, from 0x0
#   Flashstart 0x3000 Release: target Rauchmelder-bcu1_Flashstart_0x3000, built by the preset
#   release-arm
#   Flashstart 0x7000 Debug: target Rauchmelder-bcu1_Flashstart_0x7000 in
#   Rauchmelder-bcu1_flashstart_debug, built by the
#   preset debug-arm; linked with the Release builds of sblib and CMSIS_CORE_LPC11xx as in
#   MCUXpresso (RELEASE_LIBRARIES)
# Artifacts <target>_v<version>.axf (+ .map, .hex, .bin)
sb_lpc11xx_add_app_variant("" ${_args})
sb_lpc11xx_add_app_variant("" ${_args} FLASH_START 0x3000)
sb_lpc11xx_add_app_variant("" ${_args} FLASH_START 0x7000 CONFIGURATIONS Debug
    RELEASE_LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm)

# As in MCUXpresso: ISO C++17 without GNU extensions (-std=c++17), plain char signed in Release.
# Only the app targets: sblib and CMSIS_CORE_LPC11xx keep gnu++17 as their MCUXpresso projects.
foreach(target Rauchmelder-bcu1 Rauchmelder-bcu1_Flashstart_0x3000
               Rauchmelder-bcu1_Flashstart_0x7000)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    target_compile_options(${target} PRIVATE
        $<$<NOT:$<CONFIG:Debug>>:-fsigned-char>
    )
endforeach()
