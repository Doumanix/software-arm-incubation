# rain

## Rain sensor SCN-RS1R1.01 info
[Manual](https://www.mdt.de/download/MDT_THB_Regensensor.pdf)  
[KNX product database](https://www.mdt.de/fileadmin/user_upload/user_upload/download/MDT_KP_SCN_01_Rain_Sensor_V11.knxprod)  

## Building
Use cmake for building, but a sparsely maintained MCUxpresso project is there
as i use that occasionally for stepping through code.
There is a logging facility which uses the ARM serial port, so no semihosting is
needed. Specifying `-DLOGGING` for cmake or adding `LOGGING` to the C++ Preprocessor 
settings in Eclipse will activate it.

This project requires my version of sblib as i made several changes to the ds18x20
and onewire classes. It also should be built with `-DSERIAL_WRITE_DIRECT` if logging
is to succeed.

CMake presets (in addition to the MCUXpresso project): `arm`, LPC1115, one target for each configuration of
the MCUXpresso project (workflow `build-arm-all`).

```
cmake --workflow --preset build-arm-all
```

LPC1115 target `rain-bim112_all` (Debug and Release), output `rain-bim112_v<version>.axf`, `.hex`, `.bin`, `.map`
in `cmake-build/<preset>/<config>/`, created by `sb_lpc11xx_add_app_variant()` in
`software-arm-lib/lpc11xx/lpc11xx_firmware.cmake`.
As in the MCUXpresso project, Debug defines `LOGGING` and all configurations link the serial logger
(`logger_arm` from `sb_lpc11xx_add_logger()`).
