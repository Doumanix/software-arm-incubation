#Applikation für einen 6-fach Taster mit RGB Hintergrundbeleuchtung

- 6 RGB LEDs werden über einen WS2803 IC angesteuert
- Infrarot LED und Sensor werden für eine Näherungssensorik verwendet

Die grundsätzlichen Funktionen wurden aus der Applikation in8-bcu1 verwendet

## Build with CMake (Bauen mit CMake)

Requires the sblib repository as `../../../software-arm-lib` (git submodule) and the GNU Arm toolchain
(environment variable `ARM_TOOLCHAIN_PATH`, e.g. Arm GNU 14.2.rel1, or `MCUXPRESSO_TOOLCHAIN_PATH`).

```
cmake --workflow --preset build-arm-all
```

| MCUXpresso configuration | CMake target | Built by (gebaut über) |
|---|---|---|
| Debug, Release | `RGBswitch_6-bcu1` | `RGBswitch_6-bcu1_all` |
| Flashstart 0x3000 Release | `RGBswitch_6-bcu1_Flashstart_0x3000` | `RGBswitch_6-bcu1_flashstart`, **Release only** (nur Release) |

Output `<target>_v1.12.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by
`sb_lpc11xx_add_app_variant()` in `software-arm-lib/lpc11xx/lpc11xx_firmware.cmake` (own start-up code, linker script,
CRP check at 0x2FC for images from 0x0). Flash for code ends at `0xF000` (last 4 KB sector = UserEeprom).
