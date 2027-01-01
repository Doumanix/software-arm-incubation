# in2-systemb host tests

Host tests (Catch2) of the in2-systemb application. The device is loaded like the ETS loads it: the connection
oriented memory and property services write the tables and the parameter segment into the interface objects 1 to 4
(`src/ets_download.cpp`). Then the device starts as at power-up from its user EEPROM, the tests switch its inputs, let
time pass and check the telegrams it sends.

## Layout

| File | Content |
|---|---|
| src/ets_download.h/.cpp | the tables of the ETS product and the download as telegrams |
| src/parameter_image.h/.cpp | the parameter segment, built from named offsets |
| src/in2_device.h/.cpp | `In2Device` (download, power-up, time) on `ScenarioDevice` of tests/common |
| src/in2_fixture.h/.cpp | builds the global BCU again for each case |
| src/test_start.cpp | no valid application, start-up delay, "In operation" |
| src/logic_support.h/.cpp | the image, start and helpers of the tests of the logics |
| src/test_logic.cpp | the logics (`[logic]`): AND and OR, contacts, external objects, start, silent logics |
| src/test_logic_output.cpp | the output of the logics (`[logic-output]`): sending conditions, values, object types |
| src/test_logic_variant.cpp | the logics of the devices with 4 and 6 inputs (`[logic]`, only in those programs) |
| src/test_switch.cpp | switching, debounce time, additional object, unsupported settings |
| src/test_switch_pair.cpp | "Switch" of two inputs as a pair: codes, additional object, incomplete pairs, lock, start |
| src/test_toggle.cpp | toggling, status object, additional object |
| src/test_send_state.cpp | sending the contact state: values, delay, cycle, bus power return |
| src/test_lock.cpp | the lock object and its behaviours |
| src/test_dimming.cpp | "Dimming" of one input: short and long keypress, time, direction, threshold |
| src/test_dimming_lock.cpp | "Dimming": the lock object |
| src/test_dimming_pair.cpp | "Dimming" of two inputs as a pair |
| src/test_blinds.cpp | "Blinds/Shutter" of one input that alternates its direction: short and long keypress, time, state |
| src/test_blinds_lock.cpp | "Blinds/Shutter" of one input that alternates its direction: the lock object |
| src/test_blinds_pair.cpp | "Blinds/Shutter" of two inputs as a pair, with "Single Object Control" and the central object |
| src/test_blinds_pressed.cpp | "Blinds/Shutter" with pressed = move, released = stop, one input and a pair |
| src/test_blinds_group.cpp | "Blinds/Shutter" group control "extra long": the same move on +3, the step on +4, one input and a pair |
| src/test_scene.cpp | "Scene" of one input: recall, save with a long keypress, time, lock |
| src/test_values.cpp | "Values", "send values" of one input: types, edges, additional object, object size, lock |
| src/test_values_pair.cpp | "Send values" of two inputs as a pair: values, additional object, incomplete pairs, lock |
| src/test_values_state.cpp | "Send values by state" of one input: types, delay, cycle, start, lock |
| src/test_value_toggle.cpp | "Toggle values" and scenes of one input: types, overrun and limit stop, long keypress and its actions, status |
| src/test_value_toggle_pair.cpp | "Toggle values" and scenes of two inputs as a pair: both orders, ends, long actions, shared place |
| src/test_value_shift.cpp | "Shift value" of two inputs as a pair: steps, limits, octet, repetition, status, lock |
| src/test_tap.cpp | "Tap several times" of one input: one object and an object each, time, long keypress, lock |
| src/test_short_long.cpp | "Switch/Send values short/long" of one input: codes, both settings, time, toggling, status, lock |
| src/test_short_long_pair.cpp | "Switch/Send values short/long" of two inputs as a pair: values, toggling, incomplete pairs, lock, download |
| src/test_group_control.cpp | The group control "long" and "extra long" of "Switch" and "Send values", one input and a pair |
| src/counter_support.h/.cpp | the image, objects and helpers of the tests of "Counting" |
| src/test_counter.cpp | "Counting" (`[counter]`): impulses, own debounce time, the 1 bit counter, reset, lock, start, silent settings |
| src/test_counter_value.cpp | "Counting", the meter reading: types, units, fractions, greatest values, setting and resetting |
| src/test_counter_state.cpp | "Counting" with a meter reading: cyclic sending, start, lock, download, silent settings |
| src/test_counter_rate.cpp | "Counting", the momentary value (`[counter-rate]`): units, first impulse, falling, percentage, overflow of the time |
| src/test_counter_variant.cpp | "Counting" on the last input of the device (`[counter]`, in all programs) |
| src/test_counter_journal.cpp | The journal of the counts in the flash (`[counter]`): entries, rounds, errors, power failures, on the emulated flash |
| src/test_counter_backup.cpp | The times at which the counts are saved (`[counter]`), with the time set by the test, also over the overflow of `millis()` |
| src/test_counter_persistence.cpp | "Counting" (`[counter]`): the counts over a power failure, a restart of the firmware and a download |
| src/counter_journal_region.cpp | the flash area of the counter journal on the emulated flash |
| src/led_support.h/.cpp | the image, objects and helpers of the tests of "LED output" |
| src/test_led.cpp | "LED output" (`[switch]`): steady, blinking, pulse, the undefined state, start-up delay, codes that are not known |
| src/test_led_pin.cpp | "LED output" (`[switch]`): the pin is an input until the function is chosen, low level at the start, stop, download, change of the function |
| src/test_led_contact.cpp | "LED output" (`[switch]`): no contact for the logics, the next channel, a pair with an LED output |
| src/test_led_variant.cpp | "LED output" on the last input of the device (`[switch]`, only in the programs for four and six inputs) |
| src/value_cases.h/.cpp | the values of every type and the settings that mute "Values", for its tests |
| src/variant_table.h | what the tests expect of the variant (device type, hardware type, number of inputs), from the table of the tests |
| src/test_variant.cpp | only in the programs for four and six inputs: number and position of the channels, hardware type, device types, last pair, memory |

## Build

```
cmake --preset x64
cmake --build --preset debug-x64
```

The application is compiled from `sensors/binary-inputs/in2-systemb` without change. The project sets the size of the
System B user EEPROM to 4096 octets like the application.

The program `in2-systemb-test_x64` is built for two inputs. The programs `in4-systemb-test_x64` and
`in6-systemb-test_x64` (CTest `in4_complete_suite` and `in6_complete_suite`) are built from the same sources for four
and six inputs with `IN2_SYSTEMB_INPUTS`; they run only the cases of `src/test_variant.cpp` and
`src/test_logic_variant.cpp` and are built together with the first program. The host emulation connects the contacts
of the channels to PIO2_3, PIO2_2, PIO2_4, PIO2_5, PIO2_7 and PIO2_8 (`In2Device::setContact`).

Each variant program has its own output directory (`in4/Release`, `in6/Release`, next to it the JUnit report), so
`ctest -j` does not mix up the results. The device type, the last octet of the hardware type and the number of channels
the tests expect are in `src/variant_table.h`, not taken from the application.
