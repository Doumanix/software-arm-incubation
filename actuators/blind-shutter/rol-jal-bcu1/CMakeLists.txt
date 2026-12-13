cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(rol-jal-bcu1 LANGUAGES C CXX VERSION 1.10)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)

set(SB_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../common" CACHE PATH
    "Path to the incubation 'common' directory")
if(NOT EXISTS "${SB_COMMON_DIR}/hand-actuation")
    message(FATAL_ERROR "common directory not found. Check setting of SB_COMMON_DIR "
                        "(${SB_COMMON_DIR})")
endif()

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project
# (MFlash64 = 0xF000)
set(ROL_JAL_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(ROL_JAL_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(rol-jal-bcu1.cmake)

set(_common_sources "")
foreach(src ${ROL_JAL_BCU1_COMMON_SRC})
    list(APPEND _common_sources "${SB_COMMON_DIR}/${src}")
endforeach()

# Firmware as the Debug and Release configurations of the MCUXpresso project (no further variants),
# target rol-jal-bcu1 and rol-jal-bcu1_all, artifacts rol-jal-bcu1_v<version>.axf (+ .map, .hex,
# .bin)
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
        ${SB_LPC11XX_APP_DEFINES}
        CPP_USE_HEAP
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)
