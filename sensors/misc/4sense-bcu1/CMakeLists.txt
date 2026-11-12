cmake_minimum_required(VERSION 3.28)

project(4sense-bcu1 LANGUAGES C CXX)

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
if(NOT EXISTS "${SB_COMMON_DIR}/lpc11xx")
    message(FATAL_ERROR "common directory not found. Check setting of SB_COMMON_DIR (${SB_COMMON_DIR})")
endif()
if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project (MFlash64 = 0xF000)
set(APP_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")

# Own start-up code and linker script, MCUXpresso uses src/cr_startup_lpc11xx.cpp and src/cr_cpp_config.cpp instead
include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)

# All sources of src/ as in the MCUXpresso project, without its start-up code
file(GLOB APP_SRC CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(FILTER APP_SRC EXCLUDE REGEX "/cr_[^/]*\\.cpp$")

# Firmware as the configurations of the MCUXpresso project (without the logger of the Debug configurations):
# one target per controller type (build variable controller_type), each Debug and Release
set(APP_TARGETS "")
foreach(controllerType TE4 TS_ARM)
    set(target "${PROJECT_NAME}_${controllerType}")
    add_executable(${target} ${APP_SRC})
    set_target_properties(${target} PROPERTIES SUFFIX ".axf")
    target_include_directories(${target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    )
    target_compile_definitions(${target} PRIVATE
        __USE_CMSIS=CMSIS_CORE_LPC11xx
        __LPC11XX__
        __NEWLIB__
        CORE_M0
        ${controllerType}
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

# out knx2header target
# the 2nd and 3rd command is so cmake gets that its been built
add_custom_command(OUTPUT src/params.h
        COMMAND knx2header -c ${CMAKE_SOURCE_DIR}/resources/conf.py
        COMMAND mkdir -p ${CMAKE_BINARY_DIR}/src
        COMMAND cp ${CMAKE_SOURCE_DIR}/src/params.h ${CMAKE_BINARY_DIR}/src/params.h
        DEPENDS conf.py)

# this force builds params.h and a debug version
add_custom_target(knxheader-dbg
        COMMAND knx2header -c ${CMAKE_SOURCE_DIR}/resources/conf.py
        COMMAND knx2header -d -o ${CMAKE_SOURCE_DIR}/test.h
        -t ${CMAKE_SOURCE_DIR}/test.cpp -c ${CMAKE_SOURCE_DIR}/resources/conf.py
        )

add_custom_target(knxclean
        COMMAND rm -f ${CMAKE_SOURCE_DIR}/test.*
        ${CMAKE_SOURCE_DIR}/src/params.*
        ${CMAKE_BINARY_DIR}/src/params.*
        ${CMAKE_SOURCE_DIR}/*.pyc)
