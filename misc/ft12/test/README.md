# Unit tests of the ft12

Host build (x64, Linux or Windows with MinGW) against the sblib repository: its `Catch` is the test framework, the
LPDU helpers of `sblib/eib/knx_lpdu.h` build and read the telegrams. The tested `CemiFrame` (`../src/cemi_frame.cpp`)
and the FT1.2 protocol functions (`../src/ft12_protocol.cpp`) have no hardware access, so the CPU emulation of the sblib
is not needed. `ft12-test_x64` compiles the sources as for the image
`ft12_cemi_arm` (`FT12_CEMI`, `SBLIB_MAX_APDU_LENGTH=254`), `ft12-test-emi_x64` runs the FT1.2 protocol tests once more
as for the image `ft12_arm` (EMI, without `FT12_CEMI`).

```sh
cmake --workflow --preset test-x64                     # configure, build and run (Debug)
./cmake-build/x64/Debug/ft12-test_x64 "[CemiFrame]"    # by tag
./cmake-build/x64/Debug/ft12-test-emi_x64              # EMI mode
```

Presets as in `misc/MultiSensorAktor/test`: configure `x64`, build `debug-x64`/`release-x64`, test
`test-debug-x64`/`test-release-x64`. `SB_PATH_TO_SBLIB_REPO` defaults to the submodule `software-arm-lib` of this
repository (`../../../software-arm-lib`, as for the application); set it for an sblib repository somewhere else.

| File | Tests |
| --- | --- |
| `src/test_cemi_frame.cpp` | `[CemiFrame]` cEMI L_Data.ind from standard and extended frames (APDU 15, 16, 244), frame with APDU 245 discarded and counted, L_Data.req to standard and extended frames (format by length, FT/EFF), additional information skipped, L_Data.con, LTE and wrong length, M_Reset and PID_COMM_MODE |
| `src/test_ft12_protocol.cpp` | `[ft12_protocol]` in both executables: DFC bit of the status response, no ACK for a REQ_STATUS and ACK for a SEND_RESET, frame count bit after the ACK of a repeated frame (FT1.2 L 248, 252, 253, 255, EMI L 24, followed by L 15) and at the repeat limit, ACK time-out from the end of the frame (L 14, 253, EMI L 24), L_Data.con (L 14, 255, EMI L 24) held back until the service of the sent L_Data.ind (L 77, EMI L 24) ends with its ACK or at the repeat limit, ACK of a repetition while a frame is held and after the end of its reception (`Ft12ReceiveState`), frame parts that fit into the transmit buffer |
