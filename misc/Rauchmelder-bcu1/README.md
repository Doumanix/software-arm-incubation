Das Programm wurde vom Rauchmeldermodul mit dem LPC922 Prozessor auf den LPC1115 ARM Prozessor portiert. 
Es wurde die Version 2.4 portiert, sodass aktuell die rm-2.4.vd1 verwendet wird.

## Build with CMake (Bauen mit CMake)

Requires the sblib repository as the neighbour folder `../software-arm-lib` of the apps repository or in
`SB_PATH_TO_SBLIB_REPO` (see the main README) and the GNU Arm toolchain
(environment variable `ARM_TOOLCHAIN_PATH`, e.g. Arm GNU 14.2.rel1, or `MCUXPRESSO_TOOLCHAIN_PATH`).

```
cmake --workflow --preset build-arm-all
```

| MCUXpresso configuration | CMake target | Built by (gebaut über) |
|---|---|---|
| Debug, Release | `Rauchmelder-bcu1` | `Rauchmelder-bcu1_all` |
| Flashstart 0x3000 Release | `Rauchmelder-bcu1_Flashstart_0x3000` | preset `release-arm`, `Rauchmelder-bcu1_flashstart` |
| Flashstart 0x7000 Debug | `Rauchmelder-bcu1_Flashstart_0x7000` | preset `debug-arm`, `Rauchmelder-bcu1_flashstart_debug` |

Output `<target>_v3.10.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by
`sb_lpc11xx_add_app_variant()` in `software-arm-lib/lpc11xx/lpc11xx_firmware.cmake` (own start-up code, linker script,
CRP check at 0x2FC for images from 0x0). Flash for code ends at `0xF000` (last 4 KB sector = UserEeprom).
MCUXpresso links the configuration Flashstart 0x7000 Debug with the Release builds of sblib and CMSIS_CORE_LPC11xx,
CMake as well (`RELEASE_LIBRARIES`, release instances `sblib_arm_release`, `CMSIS_CORE_LPC11xx_arm_release`).
