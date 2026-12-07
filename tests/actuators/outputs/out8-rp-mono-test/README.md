# RP out8 monostable host checks

Configure this directory with a native compiler, CMake and Ninja, build and run
it with CTest. Use an isolated build directory or a cmake-build-* directory in a
checkout.

```
cmake -S . -B cmake-build-host -G Ninja -DSB_PATH_TO_SBLIB_REPO=<lib checkout>
cmake --build cmake-build-host
ctest --test-dir cmake-build-host --output-on-failure
```

The run passes if CTest reports the test as passed; the executable
`out8_rp_mono_test` then prints a line starting with `OUT8_MONO_HOST_PASS` and
exits with 0. On a failure it prints `OUT8_MONO_HOST_FAIL` and exits with 1.

The executable compiles the actual Outputs and Out8RpPwm implementation against
GPIO/PWM register and pad models. It also uses the library's real Timeout class.
The groups in `test.cpp` cover the gate configuration and the channel, timing
and divider behavior of the driver. The hardware API stubs record the
configuration passed by the real driver, levels, enabled slices and pad mux.

The model observes register requests; it does not simulate the Pico SDK compare
double-buffering, analog power, bus load or actual waveform timing. Physical
signal acceptance remains separate. No fixture communicates with hardware.
