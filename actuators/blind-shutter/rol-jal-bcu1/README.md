# rol-jal-bcu1
# z.Zt. einzige implementierte Funktion ist Handbedienung
# currently the only implemented function is manual operation

english:
This is an application that uses the [SBLib](https://selfbus.org) with BCU1 emulation.
The emulated device is a Jung 2204REGH KNX shutter actuator 4-gang AC 230 V.

deutsch:
Das ist eine Applikation welche die [SBLib](https://selfbus.org) mit BCU1 Emulation verwendet.
Das simulierte Gerät ist ein Jung 2204REGH KNX Jalousieaktor 4fach AC 230 V.

See config.h for additional information.

## Build with CMake (Bauen mit CMake)

Requires the sblib repository as the neighbour folder `../software-arm-lib` of the apps repository or in
`SB_PATH_TO_SBLIB_REPO` (see the main README) and the GNU Arm toolchain
(environment variable `ARM_TOOLCHAIN_PATH`, e.g. Arm GNU 14.2.rel1, or `MCUXPRESSO_TOOLCHAIN_PATH`).

```
cmake --workflow --preset build-arm-all
```

| MCUXpresso configuration | CMake target | Built by (gebaut über) |
|---|---|---|
| Debug, Release | `rol-jal-bcu1` | `rol-jal-bcu1_all` |

Output `<target>_v1.10.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by
`sb_lpc11xx_add_app_variant()` in `software-arm-lib/lpc11xx/lpc11xx_firmware.cmake` (own start-up code, linker script,
CRP check at 0x2FC for images from 0x0). Flash for code ends at `0xF000` (last 4 KB sector = UserEeprom).
