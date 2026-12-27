# in2-systemb

Push button interface with two inputs for the RP2350 (Pico 2), a SYSTEM B device (mask 07B0h, without KNX Secure).
It emulates the MDT binary input BE-02001.03S: the ETS loads the product database of that device (application
0476h, version 10h) and the firmware evaluates the parameters the ETS has loaded. The application is built for the
Pico 2 test board only; it uses the sblib `main()` and no MemMapper.

The product database is not part of this repository.

## Identity

| | |
|---|---|
| Manufacturer | 0083h |
| Application | 0476h, version 10h |
| Hardware type (`PID_HARDWARE_TYPE`) | `00 83 00 00 04 4D` |
| Mask | 07B0h |
| User EEPROM | 4096 octets (`SBLIB_SYSTEMB_USER_EEPROM_SIZE`) |

The constants are in `src/config.h`.

## Pins

| Function | Pin |
|---|---|
| Input 1 | GPIO2 (pull-up, contact to GND) |
| Input 2 | GPIO3 (pull-up, contact to GND) |
| Run LED | `PIN_RUN`: slow blink while the application runs, fast blink otherwise |

## Behaviour

- The device sends nothing until the ETS has loaded a valid application: the interface objects 1 to 4 are loaded, the
  parameter segment has at least 2008 octets and the device type (offset 2006) is 1. After a download the parameters
  are read again.
- After the start-up delay the object "In operation" (ETS object 217) is sent with the value 1, and cyclically if the
  cycle time is set.

## Build

```
cmake --preset rp2350-pico2
cmake --build --preset debug-rp2350-pico2
cmake --build --preset release-rp2350-pico2
```

`PICO_SDK_PATH` points to the Pico SDK 2.2.0, `ARM_TOOLCHAIN_PATH` or `MCUXPRESSO_TOOLCHAIN_PATH` to the
arm-none-eabi toolchain. The output is `cmake-build/rp2350-pico2/<config>/in2-systemb_pico2tb_v<version>.elf`,
`.bin`, `.hex` and `.map`. Host tests: `tests/sensors/binary-input/in2-systemb-test`.

## Scope and known gaps

Done: start-up and the object "In operation".

Not yet: the functions of the inputs (switching, toggling, sending the state, lock object). Every other function of
the product (dimming, blinds, values, scenes, counters, logic, LEDs) and the devices with 4 and 6 inputs are
planned.
