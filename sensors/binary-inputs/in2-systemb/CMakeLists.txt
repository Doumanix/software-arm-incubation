cmake_minimum_required(VERSION 3.28)

# Push button interface with 2, 4 or 6 inputs, SYSTEM B (mask 07B0h), for the RP2350 (Pico 2) only. Uses the sblib
# main(), the Pico SDK start-up code and linker script and the SYSTEM B user EEPROM in the sblib storage area at the
# end of the flash. See README.md.
set(SBLIB_MCU "RP2350" CACHE STRING "Target microcontroller (RP2350 only)")
if(NOT SBLIB_MCU STREQUAL "RP2350")
    message(FATAL_ERROR "in2-systemb builds for the RP2350 only (SBLIB_MCU=${SBLIB_MCU})")
endif()

# Path to the sblib repository (SBLIB_REPO, SBLIB_PATH)
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)
if(NOT EXISTS "${SBLIB_PATH}")
    message(FATAL_ERROR "sblib project not found. Check setting of SB_PATH_TO_SBLIB_REPO/SBLIB_PATH (${SBLIB_PATH})")
endif()

# The ETS product needs 2008 octets of parameters and the tables of 277 group objects: the largest user EEPROM of
# SYSTEM B (4096 octets, one flash sector). The sblib reads this variable when it is added below.
set(SBLIB_SYSTEMB_USER_EEPROM_SIZE 4096 CACHE STRING "Size of the System B user EEPROM in octets" FORCE)

# The counts are saved when the bus is at rest (Bus::idle()), which the sblib offers with this option. The sblib reads it
# when it is added below.
set(SBLIB_BUS_SEND_RESULT ON CACHE BOOL "Bus::sendStatus() and Bus::idle() for the application" FORCE)

include(${SBLIB_REPO}/cmake/rp2350/pico_sdk_setup.cmake)

project(in2-systemb LANGUAGES C CXX ASM VERSION 0.01)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

pico_sdk_init()

add_subdirectory(${SBLIB_PATH} sblib)

set(IN2_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names")

# The Pico SDK toolchain does not set CMAKE_SIZE; look for size next to the compiler.
if(NOT CMAKE_SIZE)
    get_filename_component(_toolchain_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    find_program(CMAKE_SIZE NAMES arm-none-eabi-size HINTS "${_toolchain_bin}" NO_DEFAULT_PATH REQUIRED)
endif()

# Name part of the images per sblib board (input pins in src/config.h)
#   pico2tb: Pico 2 test board
if(SBLIB_BOARD STREQUAL "pico2_testboard")
    set(IN2_SYSTEMB_BOARD "pico2tb")
else()
    message(FATAL_ERROR "in2-systemb: no variant for SBLIB_BOARD=${SBLIB_BOARD} (add the input pins in src/config.h)")
endif()

# Number of inputs of each image, the values src/config.h knows
set(IN2_SYSTEMB_INPUT_COUNTS 2 4 6)

set(IN2_SYSTEMB_SRC
    ${CMAKE_CURRENT_LIST_DIR}/src/app_main.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/blind_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/channel_lock.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/channel_pair.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/key_action.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/key_stages.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/contact_state_sequence.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/counter_backup.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/counter_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/counter_journal.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/counter_journal_region.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/counter_rate.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/counter_value.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/dim_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/dim_steps_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/group_control.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/input_application.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/input_channel.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/led_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/logic_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/long_keypress.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/parameters.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/press_trigger.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/scene_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/sequence_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/short_long_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/short_long_setting.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/switch_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/switch_pair_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tap_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/toggle_value_list.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/toggle_state.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/value_field.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/value_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/value_shift_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/value_state_function.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/value_toggle_function.cpp
)

# Adds the image with <inputs> inputs (in<inputs>-systemb_<board>); the settings are the same for all images
function(in2_systemb_add_target inputs)
    if(NOT inputs IN_LIST IN2_SYSTEMB_INPUT_COUNTS)
        message(FATAL_ERROR "in2-systemb: ${inputs} inputs is not a variant (${IN2_SYSTEMB_INPUT_COUNTS})")
    endif()
    set(target "in${inputs}-systemb_${IN2_SYSTEMB_BOARD}")
    set(base "${target}_v${IN2_SW_VERSION}")

    add_executable(${target} ${IN2_SYSTEMB_SRC})
    set_target_properties(${target} PROPERTIES OUTPUT_NAME "${base}")
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src)
    target_compile_definitions(${target} PRIVATE IN2_SYSTEMB_INPUTS=${inputs})
    target_compile_options(${target} PRIVATE -Wall -Wextra)
    target_link_libraries(${target} PRIVATE pico_stdlib sblib_rp2350)
    target_link_options(${target} PRIVATE "-Wl,-Map=$<TARGET_FILE_DIR:${target}>/${base}.map")
    pico_enable_stdio_uart(${target} 0)
    pico_enable_stdio_usb(${target} 0)

    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${target}>
        COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${target}> $<TARGET_FILE_DIR:${target}>/${base}.hex
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${target}> $<TARGET_FILE_DIR:${target}>/${base}.bin
        VERBATIM
    )
    message(STATUS "in2-systemb RP2350 target: ${target}")
endfunction()

set(IN2_SYSTEMB_TARGETS "")
foreach(inputs IN LISTS IN2_SYSTEMB_INPUT_COUNTS)
    in2_systemb_add_target(${inputs})
    list(APPEND IN2_SYSTEMB_TARGETS "in${inputs}-systemb_${IN2_SYSTEMB_BOARD}")
endforeach()
add_custom_target(${PROJECT_NAME}_all DEPENDS ${IN2_SYSTEMB_TARGETS})
