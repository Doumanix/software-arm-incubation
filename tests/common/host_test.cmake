# Common part of the CMake projects of the host tests of the applications (Catch2).
# Include it after project() in the CMakeLists.txt of a test project:
#     include(${CMAKE_CURRENT_SOURCE_DIR}/../../../common/host_test.cmake)
# It sets TARGET (<project>_<architecture>), adds sblib-test_<architecture> and provides
# host_test_add_executable() and host_test_add_cases(). See README.md in this directory.

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # Creates compile_commands.json file for easier debugging and IDE support

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(HOST_TEST_COMMON_DIR "${CMAKE_CURRENT_LIST_DIR}")
get_filename_component(HOST_TEST_APPS_REPO "${HOST_TEST_COMMON_DIR}/../.." ABSOLUTE)

# Path to the sblib repository, by default the submodule software-arm-lib in the apps repository.
# A relative path is relative to the directory of the test project.
set(SB_PATH_TO_SBLIB_REPO "${HOST_TEST_APPS_REPO}/software-arm-lib" CACHE PATH "Path to the sblib repository (e.g. /home/user/sblib)")
if(IS_ABSOLUTE "${SB_PATH_TO_SBLIB_REPO}")
    set(_sblib_repo "${SB_PATH_TO_SBLIB_REPO}")
else()
    set(_sblib_repo "${CMAKE_CURRENT_SOURCE_DIR}/${SB_PATH_TO_SBLIB_REPO}")
endif()
get_filename_component(SBLIB_REPO "${_sblib_repo}" ABSOLUTE)

set(CATCH_PATH "${SBLIB_REPO}/Catch" CACHE PATH "Path to the Catch project")
set(SBLIB_PATH "${SBLIB_REPO}/sblib" CACHE PATH "Path to the sblib project")
set(SBLIB_TEST_PATH "${SBLIB_REPO}/test/sblib" CACHE PATH "Path to the sblib-test project")

foreach(_required_dir
        "${CATCH_PATH}"
        "${SBLIB_PATH}"
        "${SBLIB_TEST_PATH}")
    if(NOT EXISTS "${_required_dir}")
        message(FATAL_ERROR "Directory not found: ${_required_dir}. Check SB_PATH_TO_SBLIB_REPO (${SBLIB_REPO}).")
    endif()
endforeach()

# Architecture of the host test. The MCUXpresso projects build -m32, the sblib host tests are
# built for x86 and x64; x64 is the architecture used by the CI.
set(SBLIB_ARCHITECTURE "x64" CACHE STRING "Architecture to build the host test for (x64, x86)")
set_property(CACHE SBLIB_ARCHITECTURE PROPERTY STRINGS x64 x86)
if(NOT SBLIB_ARCHITECTURE MATCHES "^(x64|x86)$")
    message(FATAL_ERROR "Unknown SBLIB_ARCHITECTURE '${SBLIB_ARCHITECTURE}'. Valid values: x64, x86")
endif()

set(TARGET ${PROJECT_NAME}_${SBLIB_ARCHITECTURE})

# Enable testing
include(CTest)

include(${CATCH_PATH}/catch.cmake)               # SBLIB_CATCH_SRC (catch.hpp)
add_subdirectory(${SBLIB_TEST_PATH} sblib-test)  # sblib-test_<arch>: cpu-emu, protocol.cpp, and sblib_<arch>

# Sources of ScenarioDevice (steps and observations of scenario tests) and of the EEPROM image text format.
# A test project with scenario tests passes them to host_test_add_executable().
set(HOST_TEST_SCENARIO_SOURCES
    ${HOST_TEST_COMMON_DIR}/scenario_device.h
    ${HOST_TEST_COMMON_DIR}/scenario_device.cpp
    ${HOST_TEST_COMMON_DIR}/eeprom_image.h
    ${HOST_TEST_COMMON_DIR}/eeprom_image.cpp
)

# host_test_add_executable(<target> <source>...)
# Adds the host test executable with Catch, the common base of this directory and the given test and
# application sources, with the common build variables, compile and link options and sblib-test_<arch>.
# The test project sets the build variables and include directories of the application.
function(host_test_add_executable _target)
    add_executable(${_target}
        ${SBLIB_CATCH_SRC}
        ${HOST_TEST_COMMON_DIR}/host_test.h
        ${HOST_TEST_COMMON_DIR}/host_test.cpp
        ${ARGN}
    )

    # The include directories of sblib, sblib-test, cpu-emu and Catch come with sblib-test_<arch>
    target_include_directories(${_target} PRIVATE
        ${HOST_TEST_COMMON_DIR}
    )

    # HOST_TEST_SOURCE_DIR: source directory of the test project, e.g. for its EEPROM image files
    target_compile_definitions(${_target} PRIVATE
        IAP_EMULATION
        HOST_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        $<$<CONFIG:Debug>:DEBUG>
        $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
    )

    target_compile_options(${_target} PRIVATE
        -Wall -Wlogical-op -Woverloaded-virtual -Wextra
        -fmessage-length=0
        -g3
        $<$<CONFIG:Debug>:-O0>
        $<$<NOT:$<CONFIG:Debug>>:-Os>
        $<$<STREQUAL:${SBLIB_ARCHITECTURE},x86>:-m32>
        $<$<STREQUAL:${SBLIB_ARCHITECTURE},x64>:-m64>
    )

    target_link_options(${_target} PRIVATE
        $<$<NOT:$<CONFIG:Debug>>:-Os>
        $<$<STREQUAL:${SBLIB_ARCHITECTURE},x86>:-m32>
        $<$<STREQUAL:${SBLIB_ARCHITECTURE},x64>:-m64>
    )

    target_link_libraries(${_target} PRIVATE sblib-test_${SBLIB_ARCHITECTURE})
endfunction()

# host_test_add_cases(<target> <suite> <case>...)
# Adds a CTest test for each Catch test case and <suite>_complete_suite, which runs all cases in
# one process. Each test writes its JUnit report next to the executable.
function(host_test_add_cases _target _suite)
    foreach(_test_case IN LISTS ARGN)
        string(REPLACE " " "_" _test_name "${_test_case}")
        add_test(NAME ${_target}_${_test_name}
            COMMAND ${_target} "${_test_case}" --order decl --reporter junit
                    --out $<TARGET_FILE_DIR:${_target}>/${_test_name}_result.xml
            WORKING_DIRECTORY $<TARGET_FILE_DIR:${_target}>)
    endforeach()
    add_test(NAME ${_suite}_complete_suite
        COMMAND ${_target} --order decl --reporter junit
                --out $<TARGET_FILE_DIR:${_target}>/complete_result.xml
        WORKING_DIRECTORY $<TARGET_FILE_DIR:${_target}>)
endfunction()
