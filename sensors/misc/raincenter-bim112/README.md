# raincenter-bim112

### Implementation of the Selfbus ESPA Tacomat Comfort Raincenter.

It brings the already in the ESPA Tacomat Comfort existing serial RS232 to the KNX-Bus.

for addition infos see also:  
- inc/config.h          additional configuration  
- inc/rc_protocol.h     contains serial protocol information  



### ETS objects used for testing:

#####  JAL-410.01 Kanal A Rolladen
|#Object | Name                      |Function                                            |DPT-Type |
|:------:|:--------------------------|:---------------------------------------------------|:-------:|
|13      |Rolladen Auf/Ab            | TapWaterRefill (on/off)                            |1.001    |
|15      |Stop                       | TapWaterExchangeActive (on/off)                    |1.001    |
|17      |Status aktuelle Richtung   | TapWaterRefill Status (on/off)                     |1.001    |
|        |                           |                                                    |         |
|20      |Status aktuelle Position   | Calibrated Fill Level in m3 * 10 (43 means 4.3m³)  |5.005    |
|22      |Akt. Position gueltig      | Alarm (on/off)                                     |1.001    |
|23      |Referenzfahrt starten      | Pump active (on/off)                               |1.001    |
|25      |Status obere Position      | AutomaticTapwaterRefill Status (on/off)            |1.001    |
|26      |Status untere Position     | ManualTapwaterRefill Status (on/off)               |1.001    |

## Build with CMake (Bauen mit CMake)
Requires the sblib repository as the neighbour folder `../software-arm-lib` of the apps repository or in
`SB_PATH_TO_SBLIB_REPO` (see the main README) and the Arm GNU toolchain
(`ARM_TOOLCHAIN_PATH`, `MCUXPRESSO_TOOLCHAIN_PATH` or `PATH`, see `cmake/toolchains/arm-none-eabi.cmake` of the sblib).

```
cmake --workflow --preset build-arm-all
```

| Target | Content (Inhalt) |
|---|---|
| `raincenter-bim112_all` | variants `TS_ARM` and `4TE`, Debug and Release |
| `raincenter-bim112_flashstart` | `raincenter-bim112_Flashstart_0x3000_TS_ARM` for the Selfbus bootloader, Release |
| `raincenter-bim112_flashstart_debug` | `raincenter-bim112_Flashstart_0x3000_TS_ARM` and `raincenter-bim112_Flashstart_0x3000_4TE`, Debug |

Variant table `RAINCENTER_VARIANTS` in `CMakeLists.txt`. Flash for code ends at `0xF000` (last 4 KB sector = UserEeprom).
CMake uses the own start-up code in all configurations (MCUXpresso only in Release). The standalone Debug images do not
fit into the flash, as in MCUXpresso. The workflow `build-arm-all` therefore builds Release and the bootloader variants in
Debug (preset `debug-flashstart-arm`); the standalone Debug targets stay and can be built explicitly:
`cmake --build --preset debug-arm`. As in MCUXpresso, `Flashstart 0x3000 Debug TS_ARM` compiles with `-Os` and
`CPP_USE_HEAP` and links the Release build of sblib, `Flashstart 0x3000 Debug 4TE` links the Release builds of sblib and
CMSIS_CORE_LPC11xx (`RELEASE_LIBRARIES`, release instances `sblib_arm_release`, `CMSIS_CORE_LPC11xx_arm_release`).

Output `.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by `sb_lpc11xx_add_app_variant()` in
`software-arm-lib/lpc11xx/lpc11xx_firmware.cmake` (own start-up code and linker script,
CRP check at 0x2FC for images from 0x0).
