# in16 host tests

Host tests (Catch2) of the in16-bim112 application, the MDT binary input BE-16000.01 (application
M-0083_A-0030-20, mask 0701). The application is built from sensors/binary-inputs/in16-bim112/{src,inc}
without change, with the build variable of the MCUXpresso project (__LPC11XX__) and the variant
BI16_TS_ARM (TS_ARM, NUM_INPUTS=16), because the test project sets no NUM_INPUTS. src/app_fixture.cpp
compiles src/app_in.cpp so that In16TestFixture can reset its channel and logic tables.

## Layout

| File | Content |
|---|---|
| images/setA.eep.txt ... setG.eep.txt | user EEPROM 0x3f00-0x4905 after the ETS download of the sets A to G |
| src/in16_device.h/.cpp | `In16Device` (steps and observations), the times of the scenarios |
| src/in16_ets_image.cpp | the application starts on every image, group addresses of the ETS project |
| src/catalog_switch.cpp | groups EP (debouncing), S (switching), Z (send state, cyclic), V (delays), WS (send value), GS (grouped switching), sets A and B |
| src/catalog_short_long.cpp | groups KL (switch short/long) and SZ (scene), set B |
| src/catalog_dim.cpp | group DI (dimming), set C |
| src/catalog_blind.cpp | group J (blind), set D |
| src/catalog_counter.cpp | group ZA (counter), set E |
| src/catalog_logic.cpp | group L (logic), set F |
| src/catalog_lock.cpp | group SP (lock), sets A, C, D, E and F |
| src/catalog_startup.cpp | groups W (start-up, bus voltage return), sets A, C and G, and R (telegram rate), set A |
| src/in16.h, src/fixture.cpp | `In16TestFixture` |
| images/bi8_defaults.eep.txt | user EEPROM 0x3f00-0x46b5 of the 8 channel application for the variant BI8_2TE_SPI, built (header) |
| src/spi_2te_board.h/.cpp | `Spi2teBoard`: shift register and 74HC595 of the 2TE boards, in place of the SPI class of the sblib |
| src/in16_spi_device.h/.cpp | `In16SpiDevice` (steps and observations) for the variant BI8_2TE_SPI |
| src/catalog_spi_input.cpp | group SPI (inputs and LEDs by SPI), variant BI8_2TE_SPI |

The scenarios are derived from the manual of the MDT binary input BE-16xxx.01. Each scenario carries
its ID in its name (`Scenario: S-01 ...`) and the source of the expectation as a comment: H is the MDT
technical manual of the binary inputs BE (7/2013), P the ETS product database of the application, and
"assumption:" marks a reading where the manual is silent or ambiguous. Scenario R-01 is dropped;
there is no set H.

`In16Device` builds on `ScenarioDevice` of tests/common. It loads the image of a set with
`loadEepromImage()` and starts the application on it; group addresses come from the image
(`mask0701GroupAddressOfObject()`, the ETS project links object k of set X to 5/x/(k+1)), object numbers
are those of the ETS. It sets the channels 'A' to 'P' (an edge is valid after the debounce time of
30 ms, this is time 0 of the scenarios), receives group writes, group responses and read requests, lets the time pass in
steps of 1 ms and records the time of every sent telegram. The clock starts at the end of the device
start-up time, or at the begin of the power-up when the power-up telegrams are kept. Channels can be 1
already at the begin of the power-up or change once during the start-up time (`PowerUpInputs`, groups W
and L). Times are checked
against the parameter value with a tolerance of 2 %, at least 2 ms (`withinCatalogTolerance()`).

Dropped scenarios have no test (L-03: the ETS hides object 81 while ext. 1B of logic 1
is not active, so it never has a group address).

## ETS images

The images hold the user EEPROM 0x3f00-0x4905 of the application after the ETS download of the sets A
to G in their ETS project. They were read from the LPC test module
with the in16 firmware (set C from its flash backup), in the text format of
tests/common (the last line holds 6 bytes). The header of each file names the source, the SHA-256 of the
read bytes and of the image:

- 0x3f70-0x3fd5 (load states, table addresses) and 0x4000-0x4905 (tables, parameters): as read.
- 0x3f00-0x3f6f and 0x3fd6-0x3fff, not read: from the flash backup of set C, equal to that of set G
  except the own address 0x3f17-0x3f18, which is set to the address of the set. Set F: from the flash
  backup read after its download, equal to the MemoryRead in both read ranges.
- Old data of earlier downloads behind the end of the address and the association table: 00.

Set F was read again after a later download: in logic 3 the external input 3A (object 86) is inverted
active and linked to 5/5/87.

`src/in16_ets_image.cpp` starts the application on each image with ScenarioDevice (application ID
00 83 00 30 20), checks that it runs and that every object linked in the ETS project has its group
address 5/x/(k+1) in the image; for set F also the parameter of the external input 3A and the counters
of the tables.

## Build and run

As the CI, with the sblib checkout as software-arm-lib in the root of the apps repository:

```
cmake --preset x64
cmake --build --preset debug-x64
ctest --preset test-debug-x64 --output-on-failure
```

An sblib elsewhere: `cmake --preset x64 -DSB_PATH_TO_SBLIB_REPO=<sblib>`.

| Run | Content |
|---|---|
| `cmake-build/x64/Debug/in16-bim112-test_x64` | all cases except hidden deviations, must pass |
| `... "[katalog]~[in16-abweichung]"` | the catalogue scenarios that agree with the application, must pass |
| `... "[in16-abweichung]"` | deviations of the application from the catalogue, fail by design; at present none |
| `... "[ets-abbild]"` | the 7 image cases |
| `... "[sp]"` | one group |

CTest runs the 7 image cases one by one and the complete suite.

## Tags

`[in16]` every case, `[katalog]` every catalogue row, one tag per group: `[ep]`, `[s]`, `[z]`, `[v]`,
`[ws]`, `[gs]`, `[kl]`, `[sz]`, `[di]`, `[j]`, `[za]`, `[l]`, `[sp]`, `[w]`, `[r]`. `[ets-abbild]` marks
the image cases.

`[in16-abweichung]` marks a case where the application deviates from the catalogue; the expectation
stays as the catalogue gives it and the comment names the code location. These cases are hidden (`[.]`)
and run only when selected. At present no case carries the tag.

The cycle of send state runs from the end of the device start-up time, which is time 0 of the clock
when the power-up telegrams are dropped; Z-03 and Z-04 therefore put the first edge at 4 s.

## Variant BI8_2TE_SPI

The second test program in16-bim112-test_2te_spi_<arch> builds the application with SPI_IO_2TE and
NUM_INPUTS=8, as the variant BI8_2TE_SPI. src/spi_2te_board.cpp defines the members of the class SPI that the
application uses, so the linker takes them instead of sblib/src/spi.cpp, and models the shift register of the
inputs on SPI0 and the 74HC595 of the LEDs on SPI1 (pins and order as in8-bcu1, `IN8_24V_2TE`). On the host a
latch pin is one word of the emulated GPIO registers: the model sees the last level written before a byte, not
each edge. A latch that is low at the read, or not written since the byte before, is counted; a latch set to 1
without the 0 before cannot be told from a pulse.

images/bi8_defaults.eep.txt is not read from a device. Its header names the sources: the system area of set A
with the device type of the application M-0083_A-0031-20 and the segment data of that application in the ETS
product database (defaults: every channel switches, rising edge ON; object 5c linked to 3/1/c), with the
debounce time and the start-up time of set A.
