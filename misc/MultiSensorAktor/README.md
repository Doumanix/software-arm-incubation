Multi-Sensor-Aktor
==================

Generic Firmware for LPC115-based controller, like TS-ARM or 4TE-Controller.
Features:
<ul>
<li> Each available pin can be independently used as:
 <ul>
   <li> Input
     <ul>
       <li> with pullup, pulldown or floating</li>
       <li> inverted or not</li>
       <li> Support for long keypress detection with separate action</li>
       <li> Input debouncer</li>
       <li> Actions on Hi/Lo: On, Off, Toggle or nothing</li>
     </ul>
   </li>
  <li> Output
    <ul>
      <li> inverted or not</li>
      <li> blinking support, on 1, on 0, on separate object</li>
      <li> blink phase on/off configurable (don't use to low number, this is no PWM!)</li>
    </ul>
   </li>
  <li> DHT11/DHT22
    <ul>
      <li> Temperature as DPT9 (16bit) and DTP14 (32bit) float</li>
      <li> Temperature offset configurable</li>
      <li> optional Fan-phase before measurement for bad ventilated environments</li>
      <li> configurable measurement interval</li>
      <li> Humidity as DPT9</li>
    </ul>
   </li>
  <li> PWM
    <ul>
      <li> 0-100% via ComObject</li>
      <li> inverted or not</li>
      <li> fixed 100Hz</li>
    </ul>
   </li>
  </ul>
 </li>
</ul>
  
Work in progress:
<ul>
<li> Support for sensors/actors on I2C, SPI
  <ul>
    <li> PCA955D 16 Bit IO extender, Input/Output/PWM as on ARM-pins</li>
    <li> CCS811</li>
    <li> BH1750</li>
    <li> DS3231</li>
    <li> iAQ-Core</li>
    <li> SHT2x</li>
    <li> radio based sensors via RFM69</li>
  </ul>
</li>
</ul>

Knxprod:
the contents of the folder KnxProd (not the folder itself) have to zipped to MultiSensorAktor.knxprod. This file can be signed with the KnxProdEditor (https://github.com/knxprodeditor/KNXprodEditor), just open and save. Do not edit in the editor, it doesn't support all necessary features! The signed knxprod can be imported into ETS5 & 6 (maybe also 4)

## Build with CMake (Bauen mit CMake)
Requires the sblib repository as `../../software-arm-lib` (git submodule) and the Arm GNU toolchain
(`ARM_TOOLCHAIN_PATH`, `MCUXPRESSO_TOOLCHAIN_PATH` or `PATH`, see `cmake/toolchains/arm-none-eabi.cmake` of the sblib).

```
cmake --workflow --preset build-arm-all
```

| Target | Content (Inhalt) |
|---|---|
| `MultiSensorAktor_all` | `MultiSensorAktor`, Debug and Release (MCUXpresso Debug, Release) |
| `MultiSensorAktor_flashstart` | `MultiSensorAktor_Flashstart_0x3000` for the Selfbus bootloader, **Release only** |

Flash for code ends at `0xE000` (MemMapper from 0xE000, see `MSA_FLASH_END`), stack reserve `0x400` as in the MCUXpresso
linker scripts. The Debug build does not fit into the flash with CMake: it links the sblib Debug build, the MCUXpresso
Debug configuration links the sblib Release library. The workflow `build-arm-all` therefore builds Release only;
the Debug target stays and can be built explicitly: `cmake --build --preset debug-arm`.

Output `.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by `sb_lpc11xx_add_app_variant()` in
`common/lpc11xx/lpc11xx_firmware.cmake` (own start-up code and linker script, CRP check at 0x2FC for images from 0x0).
