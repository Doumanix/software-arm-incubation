# led-4-channels-bim112

## Build with CMake (Bauen mit CMake)

Requires the sblib repository as `../../../software-arm-lib` (git submodule) and the GNU Arm toolchain
(environment variable `ARM_TOOLCHAIN_PATH`, e.g. Arm GNU 14.2.rel1, or `MCUXPRESSO_TOOLCHAIN_PATH`).

```
cmake --workflow --preset build-arm-all
```

| MCUXpresso configuration | CMake target | Built by (gebaut über) |
|---|---|---|
| Debug, Release | `led-4-channels-bim112` | `led-4-channels-bim112_all` |

Output `<target>_v0.01.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by
`sb_lpc11xx_add_app_variant()` in `software-arm-lib/lpc11xx/lpc11xx_firmware.cmake` (own start-up code, linker script,
CRP check at 0x2FC for images from 0x0). Flash for code ends at `0xF000` (last 4 KB sector = UserEeprom).
Unlike the MCUXpresso configuration Debug (NXP start-up code `src/cr_startup_lpc11xx.cpp`), CMake uses the own
start-up code from `software-arm-lib/lpc11xx` in Debug too.
