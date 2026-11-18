Das Programm wurde vom Rauchmeldermodul mit dem LPC922 Prozessor auf den LPC1115 ARM Prozessor portiert. 
Es wurde die Version 2.4 portiert, sodass aktuell die rm-2.4.vd1 verwendet wird.

## Build with CMake (Bauen mit CMake)

Requires the sblib repository as `../../software-arm-lib` (git submodule) and the GNU Arm toolchain
(environment variable `ARM_TOOLCHAIN_PATH`, e.g. Arm GNU 14.2.rel1, or `MCUXPRESSO_TOOLCHAIN_PATH`).

```
cmake --workflow --preset build-arm-all
```

| MCUXpresso configuration | CMake target | Built by (gebaut über) |
|---|---|---|
| Debug, Release | `Rauchmelder-bcu1` | `Rauchmelder-bcu1_all` |
| Flashstart 0x3000 Release | `Rauchmelder-bcu1_Flashstart_0x3000` | preset `release-arm`, `Rauchmelder-bcu1_flashstart` |
| Flashstart 0x7000 Debug | `Rauchmelder-bcu1_Flashstart_0x7000` | no preset (kein Preset), see below |

Output `<target>_v3.10.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by
`sb_lpc11xx_add_app_variant()` in `common/lpc11xx/lpc11xx_firmware.cmake` (own start-up code, linker script,
CRP check at 0x2FC for images from 0x0). Flash for code ends at `0xF000` (last 4 KB sector = UserEeprom).
MCUXpresso links the configuration Flashstart 0x7000 Debug with the Release builds of sblib and CMSIS_CORE_LPC11xx.
CMake links the libraries of the build configuration (Debug), the image then does not fit between 0x7000 and 0xF000.
Build it explicitly: `cmake --build --preset debug-arm --target Rauchmelder-bcu1_Flashstart_0x7000`.
