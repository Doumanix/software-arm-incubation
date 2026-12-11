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
      <li> fixed 100Hz, on every pin, hardware timers where possible (see "PWM outputs" below)</li>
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
    <li> BME688: temperature, humidity, pressure, gas resistance (no IAQ), Bosch BME68x Sensor API in `src/bme68x`</li>
    <li> radio based sensors via RFM69</li>
  </ul>
</li>
</ul>

Knxprod:
the contents of the folder KnxProd (not the folder itself) have to zipped to MultiSensorAktor.knxprod. This file can be signed with the KnxProdEditor (https://github.com/knxprodeditor/KNXprodEditor), just open and save. Do not edit in the editor, it doesn't support all necessary features! The signed knxprod can be imported into ETS5 & 6 (maybe also 4)

## Build with CMake (Bauen mit CMake)
Requires the sblib repository as the neighbour folder `../software-arm-lib` of the apps repository or in
`SB_PATH_TO_SBLIB_REPO` (see the main README) and the Arm GNU toolchain
(`ARM_TOOLCHAIN_PATH`, `MCUXPRESSO_TOOLCHAIN_PATH` or `PATH`, see `cmake/toolchains/arm-none-eabi.cmake` of the sblib).

```
cmake --workflow --preset build-arm-all        # user EEPROM in the flash (default)
cmake --workflow --preset build-arm-spi-all    # user EEPROM in an SPI EEPROM M95512R at SSP1
```

| Target | Content (Inhalt) |
|---|---|
| `MultiSensorAktor_all` | `MultiSensorAktor`, Debug and Release (MCUXpresso Debug, Release) |
| `MultiSensorAktor_flashstart` | `MultiSensorAktor_Flashstart_0x3000` for the Selfbus bootloader, **Release only** |

The cache variable `MSA_USER_EEPROM` chooses where the configuration is kept (see "Configuration memory" below):

| `MSA_USER_EEPROM` | Preset | Artifact names | Flash for code |
|---|---|---|---|
| `flash` (default) | `arm` | `MultiSensorAktor[_Flashstart_0x3000]_v<version>` | up to `0xE000` (`MSA_FLASH_END`) |
| `M95512R` | `arm-spi` | `..._M95512R_v<version>`, e.g. `MultiSensorAktor_M95512R_v0.16` | up to `0x10000` |
| `MB85RS256B` | `arm`, `-DMSA_USER_EEPROM=MB85RS256B` | `..._MB85RS256B_v<version>` | up to `0x10000` |

With the configuration in the flash the code ends before the I2C configuration (0xE100) and the user EEPROM sector
(0xF000). The chip variants link `linkscripts/MultiSensorAktor_flash_end.ld` after the generated linker script: its
`ASSERT` stops the link if the image reaches behind `0x10000`. With the chip, SSP1 (PIO3_2, PIO2_2, PIO2_3, PIO2_4)
can't be configured as ARM pins (`ARMPinItem::Reserved()`).

Stack reserve `0x500` as in the MCUXpresso linker scripts (worst case 1128 B: BME688 + bus ISR; without BME688
1080 B: group telegram + bus ISR). As the MCUXpresso Debug configuration, the Debug build links the Release builds of
sblib and CMSIS_CORE_LPC11xx (`RELEASE_LIBRARIES`, release instances `sblib_arm_release`,
`CMSIS_CORE_LPC11xx_arm_release`). The Bosch BME68x Sensor API (`src/bme68x/bme68x.c`) is compiled with `-Os` in Debug
too, otherwise the Debug image would not fit (MCUXpresso: optimization of the C compiler in Debug).

Output `.axf`, `.hex`, `.bin`, `.map` in `cmake-build/<preset>/<config>/`, created by `sb_lpc11xx_add_app_variant()` in
`software-arm-lib/lpc11xx/lpc11xx_firmware.cmake`: own start-up code (`startup_lpc11xx.cpp`, `libc_stubs.cpp`) and
linker script generated from `lpc11xx_app.ld.in`, neither the start-up code nor the run-time library of NXP; CRP
check at 0x2FC for images from 0x0. The MCUXpresso project uses the same start-up code and sections
(`lpc11xx_mcux_*.ld` of the library with `--defsym` for flash end and stack reserve), with the user EEPROM in the flash.

## PWM outputs

Every ARM pin can be a PWM output (100 Hz, value 0-255 from the 1-byte object, 255 = on all the time), all at once
if need be. `PwmController` (`inc/PwmController.h`) drives a pin with a timer in its PWM mode if the pin has a match
output of a free timer, and switches all other pins in software from the interrupt of CT32B1: one interrupt at the
start of each period and one per point in time a pin changes. CT16B1 belongs to the bus and is never used.

| timer | period | match outputs used for PWM | on the io-16x-fused-fm |
| --- | --- | --- | --- |
| CT16B0 | MR3 | MR0 PIO0_8/PIO3_0, MR1 PIO0_9/PIO3_1, MR2 PIO3_2 | IO9, IO12 |
| CT32B0 | MR1 | MR0 PIO1_6/PIO2_5, MR2 PIO0_1/PIO2_7, MR3 PIO0_11/PIO2_8 | IO3, IO15, IO16 |
| CT32B1 | MR0 | MR3 PIO1_4 (MR1: edges of the software pins) | IO13 |

A match register drives all of its pins alike, so only the first pin of a register (in the order of the channels)
gets it; the others become software pins. On the io-16x-fused-fm 6 of the 16 IOs are hardware pins, of all 36 pins
of the application 7.

Differences between the two kinds:
- A hardware pin runs without the CPU, also while the flash is written (interrupts off for about 100 ms per page,
  during a download). It takes a new value at once; if the pin had not switched in that period yet and the new switch
  point is already past, it stays low for the rest of this one period (the start level, "on" if inverted).
- A software pin takes a new value at the start of the next period. Its interrupt has the low priority, below the bus:
  its edges come some microseconds late while the bus interrupt runs, and they stand still while the interrupts are
  off (writing the flash). It costs at most one interrupt per period and pin.

`Invert` ("Ausgang invertieren", 0x80 from ETS) swaps the levels. With "Festen PWM-Wert bei Sperre setzen" the fixed
value applies while the lock object is 1 and the value object while it is 0, as "Sperren bei AN" of the switching outputs
(`PWMPin::targetValue()`; before, it was the other way round, so after a start the fixed value applied until the lock
object was written once). The status object isn't sent. PWM pins of a PCA9555D still output nothing.

## Unit tests

`test/` builds the unit tests on the host (x64) against the CPU emulation and Catch of the sblib repository,
see `test/README.md`: `cmake --workflow --preset test-x64` there, `test-x64-spi` for the sources of the chip variant.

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
