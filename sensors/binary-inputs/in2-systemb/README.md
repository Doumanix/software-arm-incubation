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
- The inputs are debounced (parameter debounce time); the state of the contacts during the start-up delay is followed,
  its changes are not sent.
- Function "Switch" of an input (main type 0), evaluated from the loaded octets and not from the selection in the ETS:
  switching (sends ON or OFF when the contact closes or when it opens) and toggling (when the contact closes, opens or
  with both). The status object (object 2 of the channel) sets the state a toggling input starts from, the status is
  requested at the start if the parameter for it says so. The additional object (object 3) sends the
  same or the opposite value; for toggling on one edge a fixed value. A channel with another function or with a
  setting this firmware does not know stays silent.
- Sending the contact state: a value for the closed and one for the open contact, each can be switched off (the
  additional object sends the same or the opposite value). A send delay (closing, opening or both) holds the contact
  change back, the opposite change within the delay cancels it and sends nothing. Cyclic sending repeats the state the
  bus knows; a contact change does not restart the cycle. After bus power return (after the start-up delay) the state is
  sent if the parameter for the state of the contact says so.
- Lock object (object 6 of the channel, value 1 locks, 0 releases) of a channel whose lock octet is not 255: contact
  changes are not sent while locked, they only change the remembered state of the contact, and a running send delay
  ends with the lock. For sending the contact state the parameter can also send the closed or the open state when the
  lock begins, or stop the cyclic sending while locked. While locked the cycle repeats the state the bus knew when the
  lock began (the state the lock sent, else the last one). Nothing is sent when the lock ends; from then on the state of
  the contact counts and the next cycle sends it.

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

Done: start-up, the object "In operation", the function "Switch" (switching, toggling, sending the contact state
with delay, cycle and the action after bus power return) with additional object and lock object.

Not supported, the channel stays silent or the setting has no effect:

- the "innovative group control" (special function of switching and toggling, long and extra long keypress): with a
  group set only the main object works;
- all other functions of the product (dimming, blinds, values, scenes, sequences, counters, switching with short and
  long keypress), the logic, the LEDs and the ECO mode;
- the devices with 4 and 6 inputs, the device type of the parameters must be the two input device.

The firmware evaluates the loaded octets. Where the product database only names codes, the behaviour is a reading of
what the ETS shows: the value 1 of the lock object locks, the cycle of the object "In operation" runs if its cycle
time is not 0, an edge does not restart cyclic sending, and the additional object of toggling on one edge sends a fixed
value. The group object table the ETS loads decides which objects communicate; "In operation" sends only if the table
enables its communication flag.
