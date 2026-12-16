cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(in16-bim112 LANGUAGES C CXX VERSION 1.12)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)

# Build options
option(IN16_BUILD_FLASHSTART
    "Additionally build the Flashstart variants for use with the Selfbus bootloader" ON)
set(IN16_FLASHSTART_ADDRESS "0x3000" CACHE STRING
    "Application start address when used with the Selfbus bootloader")
# Flash end as in the MCUXpresso project (MFlash64 up to 0xF000, the last flash sector holds the
# sblib UserEeprom)
# and a stack reserve below the heap
set(IN16_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(IN16_STACK_SIZE "0x400" CACHE STRING "Stack reserve, the heap stays below it")
set(IN16_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(in16-bim112.cmake)

# definitions for all variants (as in the MCUXpresso build configurations)
set(IN16_COMMON_DEFINES
    ${SB_LPC11XX_APP_DEFINES}
    CPP_USE_HEAP
)

# Build variants of the MCUXpresso project (name = configuration name without Debug/Release, spaces
# as "_")
#   BI4/BI8/BI16: binary inputs (NUM_INPUTS), UI6: universal interface with LEDs (LED),
#   TS_ARM/4TE: controller, Fused_IOs: controller with fused IOs (FUSED_IO, __LPC11XX_FUSED_IO__),
#   inverted: inverted inputs (INVERT)
#   Format: "<name>|<flashstart>|<define>,<define>,..."
#   <flashstart>: FS = also as Flashstart variant (MCUXpresso "Flashstart 0x3000 Release <name>"), -
#   = standalone only
# Debug in MCUXpresso only for BI16_TS_ARM, BI16_TS_ARM_inverted, BI16_4TE, BI16_4TE_inverted,
# BI8_TS_ARM, BI8_4TE,
# BI16_Fused_IOs and all UI6 variants; CMake builds every standalone variant in Debug and Release.
set(IN16_VARIANTS
    "BI4_TS_ARM|-|TS_ARM,NUM_INPUTS=4"
    "BI4_TS_ARM_inverted|-|TS_ARM,NUM_INPUTS=4,INVERT"
    "BI8_TS_ARM|FS|TS_ARM,NUM_INPUTS=8"
    "BI8_TS_ARM_inverted|-|TS_ARM,NUM_INPUTS=8,INVERT"
    "BI8_4TE|FS|TE4,NUM_INPUTS=8"
    "BI8_4TE_inverted|-|TE4,NUM_INPUTS=8,INVERT"
    "BI16_TS_ARM|FS|TS_ARM,NUM_INPUTS=16"
    "BI16_TS_ARM_inverted|-|TS_ARM,NUM_INPUTS=16,INVERT"
    "BI16_4TE|-|TE4,NUM_INPUTS=16"
    "BI16_4TE_inverted|-|TE4,NUM_INPUTS=16,INVERT"
    "BI16_Fused_IOs|FS|FUSED_IO,__LPC11XX_FUSED_IO__,NUM_INPUTS=16"
    "UI6_TS_ARM|FS|TS_ARM,NUM_INPUTS=6,LED"
    "UI6_TS_ARM_inverted|FS|TS_ARM,NUM_INPUTS=6,LED,INVERT"
    "UI6_Fused_IOs|FS|FUSED_IO,__LPC11XX_FUSED_IO__,NUM_INPUTS=6,LED"
    "UI6_Fused_IOs_inverted|FS|FUSED_IO,__LPC11XX_FUSED_IO__,NUM_INPUTS=6,LED,INVERT"
)

# One firmware target per variant, <project>_<variant>[_Flashstart_<address>]
# (sb_lpc11xx_add_app_variant() in
# lpc11xx/lpc11xx_firmware.cmake): standalone from 0x0, Debug and Release (target in16-bim112_all),
# and with
# IN16_BUILD_FLASHSTART for the Selfbus bootloader from IN16_FLASHSTART_ADDRESS, Release only
# (target in16-bim112_flashstart)
foreach(variant ${IN16_VARIANTS})
    string(REPLACE "|" ";" _parts "${variant}")
    string(REPLACE "," ";" _parts "${_parts}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _flashstart)
    list(REMOVE_AT _parts 0 1)
    set(_args
        FLASH_END ${IN16_FLASH_END}
        STACK_SIZE ${IN16_STACK_SIZE}
        VERSION ${IN16_SW_VERSION}
        SOURCES ${IN16_BIM112_SRC}
        # include order as in the MCUXpresso project
        INCLUDE_DIRECTORIES
            ${SBLPC_DIR}/inc
            ${SBLIB_PATH}/inc
            ${CMAKE_CURRENT_SOURCE_DIR}/inc
        DEFINES ${IN16_COMMON_DEFINES} ${_parts}
        LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
    )
    sb_lpc11xx_add_app_variant(${_name} ${_args})
    if(IN16_BUILD_FLASHSTART AND _flashstart STREQUAL "FS")
        sb_lpc11xx_add_app_variant(${_name} ${_args} FLASH_START ${IN16_FLASHSTART_ADDRESS})
    endif()
endforeach()
