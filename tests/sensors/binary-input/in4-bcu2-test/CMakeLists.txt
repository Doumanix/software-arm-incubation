cmake_minimum_required(VERSION 3.28)

# Host tests of the in4-bcu2 application (Catch2): the channel type of each input decides whether it sends.
# The application is compiled from sensors/binary-inputs/in4-bcu2 without change.
project(in4-bcu2-test LANGUAGES CXX)

# Common part of the host tests: sblib, Catch, sblib-test_<arch>, architecture, TARGET
include(${CMAKE_CURRENT_SOURCE_DIR}/../../../common/host_test.cmake)

set(IN4_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../sensors/binary-inputs/in4-bcu2" CACHE PATH "Path to the in4-bcu2 application")

foreach(_required_dir
        "${IN4_APP_DIR}/src")
    if(NOT EXISTS "${_required_dir}")
        message(FATAL_ERROR "Directory not found: ${_required_dir}.")
    endif()
endforeach()

set(IN4_TEST_SRC
    src/main.cpp
    src/in4_device.h
    src/in4_device.cpp
    src/channel_type.cpp
)

# Application sources as in in4-bcu2.cmake
set(IN4_APP_SRC
    ${IN4_APP_DIR}/src/app_in4.cpp
    ${IN4_APP_DIR}/src/app_main.cpp
)

host_test_add_executable(${TARGET}
    ${HOST_TEST_SCENARIO_SOURCES}
    ${IN4_TEST_SRC}
    ${IN4_APP_SRC}
)

target_include_directories(${TARGET} PRIVATE
    ${IN4_APP_DIR}/src
)

target_compile_definitions(${TARGET} PRIVATE
    __LPC11XX__
)

host_test_add_cases(${TARGET} in4)
