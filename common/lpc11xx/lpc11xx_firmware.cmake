# Own start-up code, C library hooks and linker script for the LPC1115 apps built with CMake
# (no NXP start-up code, no NXP run-time library).
#
# CMake uses this file and lpc11xx_app.ld.in, which sets MEMORY, the memory symbols and __StackSize and includes
# the sections from lpc11xx_app_sections.ld. MCUXpresso projects that are switched to the own start-up code
# (e.g. misc/MultiSensorAktor, sensors/binary-inputs/in16-bim112) link this directory as src/lpc11xx and include
# the same lpc11xx_app_sections.ld from their linkscripts/<project>_mcux_<layout>.ld; the other MCUXpresso projects
# still compile their own src/ with cr_startup_lpc11xx.cpp.
#
# Usage in the CMakeLists.txt of an app, after add_executable(<target> ...) without cr_startup_lpc11xx.cpp
# and cr_cpp_config.cpp:
#   include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)
#   sb_lpc11xx_firmware(<target> <flashEnd> [FLASH_START <address>] [STACK_SIZE <bytes>])
#
# Requires SBLIB_PATH (sblib directory of the sblib repository) for the CRP check script.

set(SB_LPC11XX_DIR "${CMAKE_CURRENT_LIST_DIR}")

# Adds the start-up code to a firmware target and links it with its own linker script.
#   target:   executable target
#   flashEnd: end of the flash area usable for code (start of the UserEeprom sector), e.g. 0xF000
#   FLASH_START: optional, start address of an image behind the Selfbus bootloader, e.g. 0x3000 (default 0x0).
#             RAM then starts at 0x100000d4, the bus updater copies 0xd4 bytes in jumpToApplication().
#   STACK_SIZE: optional, stack reserve __StackSize, _sbrk() keeps the heap below it (default 0x800)
# Writes <name>.map, <name>.hex and <name>.bin next to the executable (<name> = OUTPUT_NAME or target name).
# Images starting at 0x0: stops the build if the word at 0x2FC is a code read protection value.
function(sb_lpc11xx_firmware target flashEnd)
    cmake_parse_arguments(PARSE_ARGV 2 _arg "" "FLASH_START;STACK_SIZE" "")
    if(_arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "sb_lpc11xx_firmware(): unknown arguments ${_arg_UNPARSED_ARGUMENTS}")
    endif()
    if(_arg_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "sb_lpc11xx_firmware(): ${_arg_KEYWORDS_MISSING_VALUES} needs a value")
    endif()
    set(SB_LPC11XX_STACK_SIZE "0x800")
    if(DEFINED _arg_STACK_SIZE)
        if(NOT _arg_STACK_SIZE MATCHES "^(0x[0-9A-Fa-f]+|[0-9]+)$")
            message(FATAL_ERROR "sb_lpc11xx_firmware(): STACK_SIZE must be a number, not '${_arg_STACK_SIZE}'")
        endif()
        set(SB_LPC11XX_STACK_SIZE "${_arg_STACK_SIZE}")
    endif()
    if(DEFINED _arg_FLASH_START AND NOT _arg_FLASH_START MATCHES "^0x[0-9A-Fa-f]+$")
        message(FATAL_ERROR "sb_lpc11xx_firmware(): FLASH_START must be a hex address, not '${_arg_FLASH_START}'")
    endif()

    set(_crpScript "${SBLIB_PATH}/../firmware_updater/bootloader/check_crp_word.cmake")
    if(NOT EXISTS "${_crpScript}")
        message(FATAL_ERROR "CRP check script not found (${_crpScript}). Check setting of SBLIB_PATH")
    endif()

    get_target_property(_name ${target} OUTPUT_NAME)
    if(NOT _name)
        set(_name "${target}")
    endif()

    set(SB_LPC11XX_LD_TARGET "${target}")
    if(NOT DEFINED _arg_FLASH_START)
        set(SB_LPC11XX_FLASH_ORIGIN "0x0")
        set(SB_LPC11XX_FLASH_LENGTH "${flashEnd}")
        set(SB_LPC11XX_RAM_ORIGIN "0x10000000")
        set(SB_LPC11XX_RAM_LENGTH "0x2000")
    else()
        math(EXPR SB_LPC11XX_FLASH_LENGTH "${flashEnd} - ${_arg_FLASH_START}" OUTPUT_FORMAT HEXADECIMAL)
        set(SB_LPC11XX_FLASH_ORIGIN "${_arg_FLASH_START}")
        set(SB_LPC11XX_RAM_ORIGIN "0x100000d4") # bus updater copies 0xd4 bytes in jumpToApplication()
        set(SB_LPC11XX_RAM_LENGTH "0x1f2c")
    endif()
    set(_linkerScript "${CMAKE_CURRENT_BINARY_DIR}/linkscripts/${target}.ld")
    configure_file("${SB_LPC11XX_DIR}/lpc11xx_app.ld.in" "${_linkerScript}" @ONLY)

    target_sources(${target} PRIVATE
        ${SB_LPC11XX_DIR}/libc_stubs.cpp
        ${SB_LPC11XX_DIR}/startup_lpc11xx.cpp
    )
    set_target_properties(${target} PROPERTIES LINK_DEPENDS "${_linkerScript};${SB_LPC11XX_DIR}/lpc11xx_app_sections.ld")
    target_link_options(${target} PRIVATE
        # Keep the handlers global with LTO, otherwise DEFINED() in the linker script is false and
        # __valid_user_code_checksum (LPC boot ROM "valid user code" check) is calculated wrong.
        -Wl,--undefined=NMI_Handler
        -Wl,--undefined=HardFault_Handler
        -T "${_linkerScript}"
        -Xlinker -Map=$<TARGET_FILE_DIR:${target}>/${_name}.map
    )

    set(_base "$<TARGET_FILE_DIR:${target}>/${_name}")
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${target}>
        COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${target}> ${_base}.hex
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${target}> ${_base}.bin
        VERBATIM
    )
    if(NOT DEFINED _arg_FLASH_START)
        # The image starts at 0x0: stop if the word at 0x2FC is a code read protection value
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -DIMAGE=${_base}.bin -P ${_crpScript}
            VERBATIM
        )
    endif()
endfunction()
