# 4Sense
This project aims to replace the old [Selfbus](https://selfbus.org/wiki/) LPC922 based 
[4Sense](https://selfbus.myxwiki.org/xwiki/bin/view/Geräte/Sensoren/4Sense_Temp_Feuchte) project with its ARM counter part.

## Downloads
[KNX product database](https://github.com/selfbus/software/raw/master/4sense/Releases/4Sense_V28B19.vd1)

## Status
Currently the implementation has most functionality of the DS18x20 series Temperature 
Sensors covered, but only the first Sensor is implemented. 

Diagnostics are currently not implemented because i have no idea what the specs are. 


## Building
I use cmake for building, but a sparsely maintained MCUxpresso project is there
as i use that occasionally for stepping through code.
There is a logging facility which uses the ARM serial port, so no semihosting is
needed. Specifying `-DLOGGING` for cmake or adding `LOGGING` to the C++ Preprocessor 
settings in Eclipse will activate it.

This project requires my version of sblib as i made several changes to the ds18x20
and onewire classes. It also should be built with `-DSERIAL_WRITE_DIRECT` if logging
is to succeed.

CMake presets (in addition to the MCUXpresso project): `arm`, LPC1115, one target for each configuration of
the MCUXpresso project (workflow `build-arm-all`, Release only).

```
cmake --workflow --preset build-arm-all
```

Variants `4TE` and `TS_ARM` (controller type).
LPC1115 targets `4sense-bcu1_all` (Debug and Release from 0x0) and `4sense-bcu1_flashstart` (Release only, behind the
Selfbus bootloader at 0x3000), output `4sense-bcu1[_Flashstart_0x3000]_<variant>_v<version>.axf`, `.hex`, `.bin`, `.map`
in `cmake-build/<preset>/<config>/`, created by `sb_lpc11xx_add_app_variant()` in
`common/lpc11xx/lpc11xx_firmware.cmake`.
As in the MCUXpresso project, Debug defines `LOGGING` and all configurations link the serial logger
(`logger_arm` from `sb_lpc11xx_add_logger()`).

The Debug targets (Debug 4TE, Debug TS_ARM) do not fit the flash (overflow by 5780 B) and are not part of the
workflow `build-arm-all`: MCUXpresso links these configurations with the Release builds of sblib and logger,
CMake with the Debug builds.
