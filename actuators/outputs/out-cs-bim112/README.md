out-cs-bim112
=============

Selfbus Output relay actuator - current sensing - BIM112

For any further information see: inc/config.h

## Build with CMake (Bauen mit CMake)

Requires the sblib repository as the neighbour folder `../software-arm-lib` of the apps repository or in
`SB_PATH_TO_SBLIB_REPO` (see the main README) and the Arm GNU toolchain
(`ARM_TOOLCHAIN_PATH`, `MCUXPRESSO_TOOLCHAIN_PATH` or `PATH`, see `cmake/toolchains/arm-none-eabi.cmake` of the sblib).

```
cmake --workflow --preset build-arm-all
```

| Target | Content (Inhalt) |
|---|---|
| `out-cs-bim112_all` | variants `2Ch`, `2Ch_wo_CS`, `6Ch` and `8Ch_wo_CS`, Debug and Release |
| `out-cs-bim112_flashstart` | `out-cs-bim112_Flashstart_0x3000_<variant>` (Selfbus bootloader), Release |

Variant table `OUT_CS_VARIANTS` in `CMakeLists.txt` (defines `HW_2CH`, `HW_2CH_WO_CS`, `HW_6CH`, `HW_8CH_WO_CS`).
Flash for code ends at `0xEA00`, the start of the MemMapper area. As in MCUXpresso, Debug compiles with `-Os` and links
the Release build of sblib (`RELEASE_LIBRARIES`).

Output `<target>_v1.21.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by
`sb_lpc11xx_add_app_variant()` in `software-arm-lib/lpc11xx/lpc11xx_firmware.cmake` (own start-up code, linker script,
CRP check at 0x2FC for images from 0x0).
