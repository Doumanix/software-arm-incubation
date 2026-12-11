# KNX USB-Interface / Busmonitor / Programmer

Firmware for the KNX-module connected to P3 (TS_ARM) MCU.

see also this [README](https://github.com/selfbus/software-arm-incubation/blob/main/misc/USB-Interface-bcu1/README.md) for the USB-Interface. 

[Thread in Selfbus forum](https://selfbus.org/forum/viewtopic.php?f=6&t=487)

### Hardware / PCB
[TS_ARM](https://github.com/selfbus/hardware-merged/tree/main/modules_lpc1115_fm/ts_arm)

## Build with CMake (Bauen mit CMake)
Requires the sblib repository as the neighbour folder `../software-arm-lib` of the apps repository or in
`SB_PATH_TO_SBLIB_REPO` (see the main README) and the Arm GNU toolchain
(`ARM_TOOLCHAIN_PATH`, `MCUXPRESSO_TOOLCHAIN_PATH` or `PATH`, see `cmake/toolchains/arm-none-eabi.cmake` of the sblib).

```
cmake --workflow --preset build-arm-all
```

| Target | Content (Inhalt) |
|---|---|
| `USB-IF_Knx_all` | `USB-IF_Knx`, Debug and Release (MCUXpresso Debug, Release) |

Sources from `../USB-IF_common` as in the MCUXpresso project. Flash for code ends at `0xF000` (last 4 KB sector = UserEeprom).

Output `.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by `sb_lpc11xx_add_app_variant()` in
`software-arm-lib/lpc11xx/lpc11xx_firmware.cmake` (own start-up code and linker script,
CRP check at 0x2FC for images from 0x0).
