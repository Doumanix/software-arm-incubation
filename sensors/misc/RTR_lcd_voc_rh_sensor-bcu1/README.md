# Raumtemperaturregler Applikation

- Display Ansteuerung (128x64 Pixel) mit Hintergrundbeleuchtung
- 2 Tasten
- CCS811 VOC Sensor
- SHT21 Temperatur und Luftfeuchtigkeitssensor

passende knxprod im [knxprod Unterordner](knxprod)

## Build with CMake (Bauen mit CMake)

Requires the sblib repository as the neighbour folder `../software-arm-lib` of the apps repository or in
`SB_PATH_TO_SBLIB_REPO` (see the main README) and the Arm GNU toolchain
(`ARM_TOOLCHAIN_PATH`, `MCUXPRESSO_TOOLCHAIN_PATH` or `PATH`, see `cmake/toolchains/arm-none-eabi.cmake` of the sblib).

```
cmake --workflow --preset build-arm-all
```

| Target | Content (Inhalt) |
|---|---|
| `RTR_lcd_voc_rh_sensor-bcu1_all` | `RTR_lcd_voc_rh_sensor-bcu1`, Debug and Release |
| `RTR_lcd_voc_rh_sensor-bcu1_flashstart` | `RTR_lcd_voc_rh_sensor-bcu1_Flashstart_0x3000` (Selfbus bootloader), Release |

Links the library `u8glib_arm` from `software-arm-lib/u8glib/CMakeLists.txt`. Flash for code ends at `0xEE00`, the
start of the MemMapper area. As in MCUXpresso, Debug links the Release builds of sblib and u8glib (`RELEASE_LIBRARIES`).

Output `<target>_v1.11.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by
`sb_lpc11xx_add_app_variant()` in `software-arm-lib/lpc11xx/lpc11xx_firmware.cmake` (own start-up code, linker script,
CRP check at 0x2FC for images from 0x0).
