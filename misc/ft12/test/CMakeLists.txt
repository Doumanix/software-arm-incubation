cmake_minimum_required(VERSION 3.28)

# Unit tests of the ft12 on the host (x64), with Catch of the sblib repository.
# The tested FT1.2 protocol functions (src/ft12_protocol.cpp) and the store of a L_Data.req
# (src/pending_data_request.cpp) have no hardware access, so the CPU emulation of the sblib is not needed.
project(ft12-test LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Path to the sblib repository, as in the CMakeLists.txt of the application: the folder software-arm-lib next to the
# apps repository
set(SB_PATH_TO_SBLIB_REPO "../../../../software-arm-lib" CACHE PATH
    "Path to the sblib repository (e.g. /home/user/sblib), absolute or relative to this directory.")
cmake_path(ABSOLUTE_PATH SB_PATH_TO_SBLIB_REPO BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} NORMALIZE
           OUTPUT_VARIABLE SBLIB_REPO)

set(SBLIB_ARCHITECTURE "x64" CACHE STRING "Architecture of the host build (only x64)")
set(CATCH_PATH ${SBLIB_REPO}/Catch CACHE PATH "Path to the Catch project")
set(SBLIB_PATH ${SBLIB_REPO}/sblib CACHE PATH "Path to the sblib")
if (NOT EXISTS "${SBLIB_PATH}/inc/sblib/eib/knx_lpdu.h")
    message(FATAL_ERROR "sblib not found. Check setting of SB_PATH_TO_SBLIB_REPO (${SBLIB_REPO})")
endif()
if(NOT SBLIB_ARCHITECTURE STREQUAL "x64")
    message(FATAL_ERROR "Only SBLIB_ARCHITECTURE x64 is supported, not ${SBLIB_ARCHITECTURE}")
endif()

include(CTest)

set(FT12_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(TARGET_X64 ${PROJECT_NAME}_x64)
add_executable(${TARGET_X64}
    src/main.cpp
    src/test_ft12_protocol.cpp
    src/test_pending_data_request.cpp
    ${FT12_DIR}/src/ft12_protocol.cpp
    ${FT12_DIR}/src/pending_data_request.cpp
)
target_include_directories(${TARGET_X64} PRIVATE
    ${FT12_DIR}/src
    ${CATCH_PATH}/inc
    ${SBLIB_PATH}/inc
)
target_compile_options(${TARGET_X64} PRIVATE -m64 -Wall -Wextra -Wno-unused-parameter -g3 $<$<CONFIG:Debug>:-O0>)
target_link_options(${TARGET_X64} PRIVATE -m64)

add_test(NAME ${TARGET_X64} COMMAND ${TARGET_X64})

# The same tests once more as for the image ft12_cemi_arm (build option FT12_CEMI in ../CMakeLists.txt), with the
# cEMI conversion; it uses the LPDU functions of the sblib (src/eib/knx_lpdu.cpp)
set(TARGET_CEMI_X64 ${PROJECT_NAME}-cemi_x64)
add_executable(${TARGET_CEMI_X64}
    src/main.cpp
    src/test_cemi_frame.cpp
    src/test_ft12_protocol.cpp
    src/test_indication_queue.cpp
    src/test_pending_data_request.cpp
    ${FT12_DIR}/src/ft12_protocol.cpp
    ${FT12_DIR}/src/cemi_frame.cpp
    ${FT12_DIR}/src/indication_queue.cpp
    ${SBLIB_PATH}/src/eib/knx_lpdu.cpp
    ${FT12_DIR}/src/pending_data_request.cpp
)
target_include_directories(${TARGET_CEMI_X64} PRIVATE
    ${FT12_DIR}/src
    ${CATCH_PATH}/inc
    ${SBLIB_PATH}/inc
)
target_compile_definitions(${TARGET_CEMI_X64} PRIVATE
    FT12_CEMI
    SBLIB_MAX_APDU_LENGTH=254
)
target_compile_options(${TARGET_CEMI_X64} PRIVATE -m64 -Wall -Wextra -Wno-unused-parameter -g3 $<$<CONFIG:Debug>:-O0>)
target_link_options(${TARGET_CEMI_X64} PRIVATE -m64)

add_test(NAME ${TARGET_CEMI_X64} COMMAND ${TARGET_CEMI_X64})
