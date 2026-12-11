# Path to the sblib repository (software-arm-lib) for the applications and their host tests.
#
# Include it before project() in the CMakeLists.txt of an application, e.g.
#     include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)
# The sblib repository is taken from the first of:
#   1. the cache variable SB_PATH_TO_SBLIB_REPO (-DSB_PATH_TO_SBLIB_REPO=<path>, preset, IDE);
#      a relative path is relative to the directory of the project (CMAKE_CURRENT_SOURCE_DIR)
#   2. the environment variable SB_PATH_TO_SBLIB_REPO; it must be an absolute path
#   3. the neighbour folder software-arm-lib next to this repository (<apps>/../software-arm-lib), with a warning
# A value taken from the environment or the neighbour folder is stored in the cache variable, but chosen again at every
# configure; a value set by the user is kept. This repository has no submodule software-arm-lib any more: a cache value
# that still points to the former submodule folder <apps>/software-arm-lib stops the configure if that folder has no
# sblib, and warns otherwise; configure with --fresh to drop it.
#
# Sets SBLIB_REPO (absolute path), SBLIB_PATH and SBLPC_DIR. Before the first project() of an LPC1115 build
# (SBLIB_MCU not set or LPC1115) without a toolchain file it sets CMAKE_TOOLCHAIN_FILE to
# <sblib repository>/cmake/toolchains/arm-none-eabi.cmake, so library and toolchain always belong together. A toolchain
# file given on the command line, in a preset or by an IDE is not changed (a warning if it is not from that repository).
# RP2350 builds take the toolchain from cmake/rp2350/pico_sdk_setup.cmake of the library.

include_guard(GLOBAL)

get_filename_component(_sb_apps_repo "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
get_filename_component(_sb_neighbour_repo "${_sb_apps_repo}/../software-arm-lib" ABSOLUTE)
set(_sb_former_submodule "${_sb_apps_repo}/software-arm-lib")

if(DEFINED SB_PATH_TO_SBLIB_REPO AND NOT "${SB_PATH_TO_SBLIB_REPO}" STREQUAL ""
   AND NOT "${SB_PATH_TO_SBLIB_REPO}" STREQUAL "${_SB_SBLIB_REPO_AUTO}")
    set(_sb_sblib_source "cache")
    set(_sb_sblib_repo "${SB_PATH_TO_SBLIB_REPO}")
    if(NOT IS_ABSOLUTE "${_sb_sblib_repo}")
        set(_sb_sblib_repo "${CMAKE_CURRENT_SOURCE_DIR}/${_sb_sblib_repo}")
    endif()
elseif(DEFINED ENV{SB_PATH_TO_SBLIB_REPO} AND NOT "$ENV{SB_PATH_TO_SBLIB_REPO}" STREQUAL "")
    set(_sb_sblib_source "environment")
    file(TO_CMAKE_PATH "$ENV{SB_PATH_TO_SBLIB_REPO}" _sb_sblib_repo)
    if(NOT IS_ABSOLUTE "${_sb_sblib_repo}")
        message(FATAL_ERROR "The environment variable SB_PATH_TO_SBLIB_REPO must be an absolute path, "
                            "not '$ENV{SB_PATH_TO_SBLIB_REPO}'")
    endif()
else()
    set(_sb_sblib_source "neighbour")
    set(_sb_sblib_repo "${_sb_neighbour_repo}")
endif()
get_filename_component(SBLIB_REPO "${_sb_sblib_repo}" ABSOLUTE)

if(_sb_sblib_source STREQUAL "cache" AND SBLIB_REPO STREQUAL _sb_former_submodule)
    # Older build directories keep the former default ../../../software-arm-lib (the removed submodule) in the cache
    if(NOT EXISTS "${SBLIB_REPO}/sblib")
        message(FATAL_ERROR "The cache variable SB_PATH_TO_SBLIB_REPO points to the former submodule folder "
                            "${SBLIB_REPO}, which has no sblib. This repository has no submodule any more; configure "
                            "with --fresh to take the environment variable SB_PATH_TO_SBLIB_REPO or the neighbour "
                            "folder ${_sb_neighbour_repo}.")
    endif()
    message(WARNING "Using the sblib in the former submodule folder ${SBLIB_REPO}, as set in the cache variable "
                    "SB_PATH_TO_SBLIB_REPO. This repository has no submodule any more and the environment variable "
                    "SB_PATH_TO_SBLIB_REPO is not used while the cache variable is set; configure with --fresh to "
                    "take it or the neighbour folder ${_sb_neighbour_repo}.")
endif()
if(NOT EXISTS "${SBLIB_REPO}/sblib")
    message(FATAL_ERROR "sblib project not found in ${SBLIB_REPO} (${_sb_sblib_source}). Set the CMake variable or the "
                        "environment variable SB_PATH_TO_SBLIB_REPO to the sblib repository.")
endif()
if(_sb_sblib_source STREQUAL "neighbour")
    message(WARNING "Using the sblib of the neighbour folder ${SBLIB_REPO}. Set the CMake variable "
                    "SB_PATH_TO_SBLIB_REPO (-DSB_PATH_TO_SBLIB_REPO=<path>) or the environment variable "
                    "SB_PATH_TO_SBLIB_REPO to the sblib repository to use.")
endif()
message(STATUS "sblib repository: ${SBLIB_REPO} (${_sb_sblib_source})")

if(_sb_sblib_source STREQUAL "cache")
    set(_SB_SBLIB_REPO_AUTO "" CACHE INTERNAL "SB_PATH_TO_SBLIB_REPO set by sblib_repo.cmake")
else()
    set(SB_PATH_TO_SBLIB_REPO "${SBLIB_REPO}" CACHE PATH "Path to the sblib repository (e.g. /home/user/sblib)" FORCE)
    set(_SB_SBLIB_REPO_AUTO "${SBLIB_REPO}" CACHE INTERNAL "SB_PATH_TO_SBLIB_REPO set by sblib_repo.cmake")
endif()

# Cache path derived from the sblib repository; a value set by the user is kept, a derived one follows the repository
function(_sb_sblib_cache_path name value doc)
    if(NOT DEFINED ${name} OR "${${name}}" STREQUAL "${_SB_SBLIB_AUTO_${name}}")
        set(${name} "${value}" CACHE PATH "${doc}" FORCE)
        set(_SB_SBLIB_AUTO_${name} "${value}" CACHE INTERNAL "${name} set by sblib_repo.cmake")
    endif()
endfunction()

_sb_sblib_cache_path(SBLIB_PATH "${SBLIB_REPO}/sblib" "Path to the sblib")
_sb_sblib_cache_path(SBLPC_DIR "${SBLIB_REPO}/vendor/CMSIS_CORE_LPC11xx" "Path to the 'CMSIS_CORE_LPC11xx' directory")

# PROJECT_NAME is not cached: this is the configure before the first project(). CMake stores the toolchain file in the
# cache; the marker tells a file set here from one given by the user.
if(NOT DEFINED PROJECT_NAME AND (NOT SBLIB_MCU OR SBLIB_MCU STREQUAL "LPC1115"))
    set(_sb_sblib_toolchain "${SBLIB_REPO}/cmake/toolchains/arm-none-eabi.cmake")
    if(DEFINED CMAKE_TOOLCHAIN_FILE AND NOT "${CMAKE_TOOLCHAIN_FILE}" STREQUAL "${_SB_SBLIB_TOOLCHAIN_AUTO}")
        message(STATUS "Toolchain file given: ${CMAKE_TOOLCHAIN_FILE}")
        file(TO_CMAKE_PATH "${CMAKE_TOOLCHAIN_FILE}" _sb_given_toolchain)
        get_filename_component(_sb_given_toolchain "${_sb_given_toolchain}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
        set(_sb_sblib_prefix "${SBLIB_REPO}/")
        if(CMAKE_HOST_WIN32)
            string(TOLOWER "${_sb_given_toolchain}" _sb_given_toolchain)
            string(TOLOWER "${_sb_sblib_prefix}" _sb_sblib_prefix)
        endif()
        string(FIND "${_sb_given_toolchain}" "${_sb_sblib_prefix}" _sb_prefix_pos)
        if(NOT _sb_prefix_pos EQUAL 0)
            message(WARNING "Toolchain file not from the selected sblib repository: ${CMAKE_TOOLCHAIN_FILE} "
                            "(sblib repository ${SBLIB_REPO}).")
        endif()
    elseif(DEFINED CMAKE_TOOLCHAIN_FILE AND NOT "${CMAKE_TOOLCHAIN_FILE}" STREQUAL "${_sb_sblib_toolchain}")
        message(WARNING "This build directory keeps the toolchain file ${CMAKE_TOOLCHAIN_FILE} of another sblib "
                        "repository. Configure with --fresh to take ${_sb_sblib_toolchain}.")
    else()
        if(NOT EXISTS "${_sb_sblib_toolchain}")
            message(FATAL_ERROR "Toolchain file not found: ${_sb_sblib_toolchain}. The sblib repository is too old; "
                                "use a library state with cmake/toolchains/arm-none-eabi.cmake or set "
                                "-DCMAKE_TOOLCHAIN_FILE=<path>.")
        endif()
        set(CMAKE_TOOLCHAIN_FILE "${_sb_sblib_toolchain}")
        set(_SB_SBLIB_TOOLCHAIN_AUTO "${_sb_sblib_toolchain}" CACHE INTERNAL
            "CMAKE_TOOLCHAIN_FILE set by sblib_repo.cmake")
        message(STATUS "Toolchain file from the sblib repository: ${CMAKE_TOOLCHAIN_FILE}")
    endif()
endif()
