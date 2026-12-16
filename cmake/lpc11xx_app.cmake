# Common part of the CMake build of an LPC11xx app. Include it right after project():
#     include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)
# Sets the language standards, adds sblib_arm and CMSIS_CORE_LPC11xx_arm of the sblib repository
# (cmake/sblib_repo.cmake), includes lpc11xx/lpc11xx_firmware.cmake and sets SB_LPC11XX_APP_DEFINES,
# the compile definitions of all LPC11xx apps. The app then only lists its sources and variants.

include_guard(DIRECTORY)

if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Only cross-compiling for ARM is supported.")
endif()

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)
# Start-up code, linker script and build variants of LPC11xx firmware
include(${SBLIB_PATH}/../lpc11xx/lpc11xx_firmware.cmake)

set(SB_LPC11XX_APP_DEFINES
    __USE_CMSIS=CMSIS_CORE_LPC11xx
    __LPC11XX__
    __NEWLIB__
    CORE_M0
    $<$<CONFIG:Debug>:DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)
