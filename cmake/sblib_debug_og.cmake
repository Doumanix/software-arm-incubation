# Debug with the -Og build of the sblib, for applications whose Debug image does not fit into the flash with the sblib
# built with -O0 (sblib_arm in Debug).
#
# Include it after add_subdirectory(${SBLIB_PATH} sblib_arm) and, if the application uses it, after
# sb_lpc11xx_add_logger(); then link ${SBLIB_ARM_DEBUG_OG} instead of sblib_arm, e.g.
#     include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_debug_og.cmake)
#     sb_lpc11xx_add_app_variant(... LIBRARIES CMSIS_CORE_LPC11xx_arm ${SBLIB_ARM_DEBUG_OG})
# Debug links sblib_arm_og (the same sblib, Debug with -Og), Release links sblib_arm (both are the same in Release).
# logger_arm links the same sblib, so an image never takes objects of both. Variants with RELEASE_LIBRARIES sblib_arm
# keep sblib_arm.

include_guard(DIRECTORY)

if(NOT TARGET sblib_arm OR NOT TARGET sblib_arm_og)
    message(FATAL_ERROR "sblib_arm_og not found. Include sblib_debug_og.cmake after add_subdirectory(\${SBLIB_PATH} "
                        "sblib_arm) and use a sblib repository with the target sblib_arm_og (${SBLIB_REPO}).")
endif()

set(SBLIB_ARM_DEBUG_OG "$<IF:$<CONFIG:Debug>,sblib_arm_og,sblib_arm>")

if(TARGET logger_arm)
    foreach(_property LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
        get_target_property(_values logger_arm ${_property})
        if(NOT _values STREQUAL "sblib_arm")
            message(FATAL_ERROR "sblib_debug_og.cmake: logger_arm links '${_values}', expected sblib_arm")
        endif()
        set_property(TARGET logger_arm PROPERTY ${_property} "${SBLIB_ARM_DEBUG_OG}")
    endforeach()
endif()
