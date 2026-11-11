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
linker scripts. As the MCUXpresso Debug configuration, the Debug build links the Release builds of sblib and
CMSIS_CORE_LPC11xx (`RELEASE_LIBRARIES`, release instances `sblib_arm_release`, `CMSIS_CORE_LPC11xx_arm_release`).

Output `.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by `sb_lpc11xx_add_app_variant()` in
`software-arm-lib/lpc11xx/lpc11xx_firmware.cmake` (own start-up code and linker script,
CRP check at 0x2FC for images from 0x0).

## Unit tests

`test/` builds the unit tests on the host (x64) against the CPU emulation and Catch of the sblib repository,
see `test/README.md`.

## Configuration memory

ETS writes two ranges: the user EEPROM of mask 0701 (0x3F00-0x4AFF, 3072 bytes: tables, load states, the
configuration of the ARM pins from 0x4800) and the segment `AS-6000` of the product database (0x6000-0x6EFF,
3840 bytes: the configuration of the I2C items). `-DMSA_USER_EEPROM=` chooses where both are kept:

| | `flash` (default) | `M95512R` / `MB85RS256B` |
| --- | --- | --- |
| user EEPROM | flash 0xF000-0xFBFF (last sector), valid if 0xFBFF isn't 0xff | chip: header 0x0000, data 0x0080-0x0C7F |
| 0x6000-0x6EFF | flash 0xE100-0xEFFF | chip: header 0x1000, data 0x1080-0x1F7F |
| RAM | one page of 256 bytes, shared by both ranges | none |
| application | 0x3000 (0x0 without bootloader) to 0xE000 | to 0x10000 |

Flash, 64 KB in sectors of 4 KB and pages of 256 bytes:

| address | `flash` | `M95512R` / `MB85RS256B` |
| --- | --- | --- |
| 0x0000-0x2FFF | bootloader | bootloader |
| 0x3000-0xDFFF | application | application |
| 0xE000-0xE0FF | allocation table of the MemMapper of earlier versions, no longer written | application |
| 0xE100-0xEFFF | 0x6000-0x6EFF, in order | application |
| 0xF000-0xFBFF | user EEPROM | application |
| 0xFC00-0xFFFF | unused | application |

The flash variant keeps both ranges where earlier versions did (`UserEepromMirror` and the MemMapper with its pages
in order behind the allocation table), so a firmware update needs no new download. Writing a page back erases it
with interrupts disabled for about 100 ms; the bus pauses meanwhile. In the chip every write goes to the chip right
away, a header with a CRC marks each range as valid; an empty chip is formatted (zeros) at the start.

The configuration doesn't move between flash and chip on its own: after changing `MSA_USER_EEPROM` the device needs a
new download with ETS. Going back from the chip to the flash, erase the flash from 0xE000 first (e.g. the full erase of
the updater), an application that reached into it would otherwise be read as configuration.
