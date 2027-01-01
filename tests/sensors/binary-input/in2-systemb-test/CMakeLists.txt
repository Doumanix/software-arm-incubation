cmake_minimum_required(VERSION 3.28)

# Host tests of the in2-systemb application (Catch2): the device is loaded like the ETS loads it and its inputs are
# switched. Modelled on the in16-bim112-test project. The application is compiled from sensors/binary-inputs/in2-systemb
# without change.
project(in2-systemb-test LANGUAGES CXX)

# The application needs the largest System B user EEPROM, as in its own build. The sblib reads the variable when it is
# added by the common part below.
set(SBLIB_SYSTEMB_USER_EEPROM_SIZE 4096 CACHE STRING "Size of the System B user EEPROM in octets" FORCE)

# The application waits for the bus to rest (Bus::idle()) before it saves the counts: the sblib offers that with this
# option. Like the variable above it is read when the sblib is added by the common part below.
set(SBLIB_BUS_SEND_RESULT ON CACHE BOOL "Bus::sendStatus() and Bus::idle() for the application" FORCE)

# Common part of the host tests: sblib, Catch, sblib-test_<arch>, architecture, TARGET
include(${CMAKE_CURRENT_SOURCE_DIR}/../../../common/host_test.cmake)

set(IN2_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../sensors/binary-inputs/in2-systemb" CACHE PATH "Path to the in2-systemb application")

if(NOT EXISTS "${IN2_APP_DIR}/src")
    message(FATAL_ERROR "Directory not found: ${IN2_APP_DIR}/src.")
endif()

# Test sources of this directory
set(IN2_TEST_SRC
    src/main.cpp
    src/in2_fixture.h
    src/in2_fixture.cpp
    src/parameter_image.h
    src/parameter_image.cpp
    src/variant_table.h
    src/ets_download.h
    src/ets_download.cpp
    src/in2_device.h
    src/in2_device.cpp
    src/test_start.cpp
    src/logic_support.h
    src/logic_support.cpp
    src/test_logic.cpp
    src/test_logic_output.cpp
    src/test_switch.cpp
    src/test_switch_pair.cpp
    src/test_toggle.cpp
    src/test_send_state.cpp
    src/test_lock.cpp
    src/test_dimming.cpp
    src/test_dimming_lock.cpp
    src/test_dimming_pair.cpp
    src/test_dimming_steps.cpp
    src/test_blinds.cpp
    src/test_blinds_lock.cpp
    src/test_blinds_pair.cpp
    src/test_blinds_pressed.cpp
    src/test_scene.cpp
    src/value_cases.h
    src/value_cases.cpp
    src/test_values.cpp
    src/test_values_pair.cpp
    src/test_values_state.cpp
    src/test_value_toggle.cpp
    src/test_value_toggle_pair.cpp
    src/test_value_shift.cpp
    src/test_tap.cpp
    src/test_short_long.cpp
    src/test_short_long_pair.cpp
    src/test_group_control.cpp
    src/test_blinds_group.cpp
    src/sequence_support.h
    src/sequence_support.cpp
    src/test_sequence.cpp
    src/led_support.h
    src/led_support.cpp
    src/test_led.cpp
    src/test_led_pin.cpp
    src/test_led_contact.cpp
    src/counter_support.h
    src/counter_support.cpp
    src/test_counter.cpp
    src/test_counter_value.cpp
    src/test_counter_state.cpp
    src/test_counter_rate.cpp
    src/test_counter_variant.cpp
    src/test_counter_journal.cpp
    src/test_counter_backup.cpp
    src/test_counter_persistence.cpp
    src/counter_journal_region.cpp
)

# Application sources: all sources of the application folder
set(IN2_APP_SRC
    ${IN2_APP_DIR}/src/app_main.cpp
    ${IN2_APP_DIR}/src/blind_function.cpp
    ${IN2_APP_DIR}/src/channel_lock.cpp
    ${IN2_APP_DIR}/src/channel_pair.cpp
    ${IN2_APP_DIR}/src/key_action.cpp
    ${IN2_APP_DIR}/src/key_stages.cpp
    ${IN2_APP_DIR}/src/contact_state_sequence.cpp
    ${IN2_APP_DIR}/src/counter_function.cpp
    ${IN2_APP_DIR}/src/counter_backup.cpp
    ${IN2_APP_DIR}/src/counter_journal.cpp
    ${IN2_APP_DIR}/src/counter_rate.cpp
    ${IN2_APP_DIR}/src/counter_value.cpp
    ${IN2_APP_DIR}/src/dim_function.cpp
    ${IN2_APP_DIR}/src/dim_steps_function.cpp
    ${IN2_APP_DIR}/src/group_control.cpp
    ${IN2_APP_DIR}/src/input_application.cpp
    ${IN2_APP_DIR}/src/input_channel.cpp
    ${IN2_APP_DIR}/src/led_function.cpp
    ${IN2_APP_DIR}/src/logic_function.cpp
    ${IN2_APP_DIR}/src/long_keypress.cpp
    ${IN2_APP_DIR}/src/parameters.cpp
    ${IN2_APP_DIR}/src/press_trigger.cpp
    ${IN2_APP_DIR}/src/scene_function.cpp
    ${IN2_APP_DIR}/src/sequence_function.cpp
    ${IN2_APP_DIR}/src/short_long_function.cpp
    ${IN2_APP_DIR}/src/short_long_setting.cpp
    ${IN2_APP_DIR}/src/switch_function.cpp
    ${IN2_APP_DIR}/src/switch_pair_function.cpp
    ${IN2_APP_DIR}/src/tap_function.cpp
    ${IN2_APP_DIR}/src/toggle_value_list.cpp
    ${IN2_APP_DIR}/src/toggle_state.cpp
    ${IN2_APP_DIR}/src/value_field.cpp
    ${IN2_APP_DIR}/src/value_function.cpp
    ${IN2_APP_DIR}/src/value_shift_function.cpp
    ${IN2_APP_DIR}/src/value_state_function.cpp
    ${IN2_APP_DIR}/src/value_toggle_function.cpp
)

host_test_add_executable(${TARGET}
    ${HOST_TEST_SCENARIO_SOURCES}
    ${IN2_TEST_SRC}
    ${IN2_APP_SRC}
)

target_include_directories(${TARGET} PRIVATE
    ${IN2_APP_DIR}/src
)

# Build variables: the application takes the pins of the LPC11xx emulation; this program is built for two inputs
target_compile_definitions(${TARGET} PRIVATE
    __LPC11XX__ IN2_SYSTEMB_INPUTS=2
)

host_test_add_cases(${TARGET} in2)

# The devices with more inputs: the same application sources and test scaffold with the number of inputs set, and the
# cases of test_variant.cpp, which are not in the program above. One small program each, registered as
# in<n>_complete_suite. The CI builds the target of this project only, so it depends on them.
set(IN2_VARIANT_TEST_SRC
    src/main.cpp
    src/in2_fixture.h
    src/in2_fixture.cpp
    src/parameter_image.h
    src/parameter_image.cpp
    src/variant_table.h
    src/ets_download.h
    src/ets_download.cpp
    src/in2_device.h
    src/in2_device.cpp
    src/test_variant.cpp
    src/logic_support.h
    src/logic_support.cpp
    src/test_logic_variant.cpp
    src/sequence_support.h
    src/sequence_support.cpp
    src/test_sequence_variant.cpp
    src/led_support.h
    src/led_support.cpp
    src/test_led_variant.cpp
    src/counter_support.h
    src/counter_support.cpp
    src/test_counter_variant.cpp
    src/counter_journal_region.cpp
)

function(in2_add_variant_test inputs)
    set(variant_target in${inputs}-systemb-test_${SBLIB_ARCHITECTURE})
    host_test_add_executable(${variant_target}
        ${HOST_TEST_SCENARIO_SOURCES}
        ${IN2_VARIANT_TEST_SRC}
        ${IN2_APP_SRC}
    )
    target_include_directories(${variant_target} PRIVATE ${IN2_APP_DIR}/src)
    target_compile_definitions(${variant_target} PRIVATE __LPC11XX__ IN2_SYSTEMB_INPUTS=${inputs})
    # an own output directory: the cases write their JUnit report next to the program, ctest -j must not mix them up
    set_target_properties(${variant_target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/in${inputs}/$<CONFIG>")
    host_test_add_cases(${variant_target} in${inputs})
    add_dependencies(${TARGET} ${variant_target})
endfunction()

foreach(inputs 4 6)
    in2_add_variant_test(${inputs})
endforeach()
