# Unit tests of the ft12

Host build (x64, Linux or Windows with MinGW) against the sblib repository: its `Catch` is the test framework, the
LPDU helpers of `sblib/eib/knx_lpdu.h` build and read the telegrams. The tested `CemiFrame` (`../src/cemi_frame.cpp`),
the FT1.2 protocol functions (`../src/ft12_protocol.cpp`) and `PendingDataRequest` (`../src/pending_data_request.cpp`)
have no hardware access, so the CPU emulation of the sblib is not needed. `ft12-test_x64` compiles the sources as for
the image `ft12_cemi_arm` (`FT12_CEMI`, `SBLIB_MAX_APDU_LENGTH=254`), `ft12-test-emi_x64` runs the FT1.2 protocol
tests and the `PendingDataRequest` tests once more as for the image `ft12_arm` (EMI, without `FT12_CEMI`).

```sh
cmake --workflow --preset test-x64                     # configure, build and run (Debug)
./cmake-build/x64/Debug/ft12-test_x64 "[CemiFrame]"    # by tag
./cmake-build/x64/Debug/ft12-test-emi_x64              # EMI mode
```

Presets as in `misc/MultiSensorAktor/test`: configure `x64`, build `debug-x64`/`release-x64`, test
`test-debug-x64`/`test-release-x64`. The sblib repository comes from `cmake/sblib_repo.cmake` as for the
application: `SB_PATH_TO_SBLIB_REPO`, otherwise the neighbour folder `software-arm-lib` next to the apps repository.

| File | Tests |
| --- | --- |
| `src/test_cemi_frame.cpp` | `[CemiFrame]` cEMI L_Data.ind from standard and extended frames (APDU 15, 16, 244), frame with APDU 245 discarded and counted, L_Data.req to standard and extended frames (format by length, FT/EFF), additional information skipped, L_Data.con, LTE and wrong length, M_Reset and PID_COMM_MODE |
| `src/test_ft12_protocol.cpp` | `[ft12_protocol]` in both executables: DFC bit of the status response, no ACK for a REQ_STATUS and ACK for a SEND_RESET, frame count bit after the ACK of a repeated frame (FT1.2 L 248, 252, 253, 255, EMI L 24, followed by L 15) and at the repeat limit, ACK time-out from the end of the frame (L 14, 253, EMI L 24), L_Data.con (L 14, 255, EMI L 24) held back until the service of the sent L_Data.ind (L 77, EMI L 24) ends with its ACK or at the repeat limit, ACK of a repetition while a frame is held and after the end of its reception (`Ft12ReceiveState`), frame parts that fit into the transmit buffer, octets received while the transmit buffer waits (frames of 20, 127, 128 octets and the longest frame) and a receive buffer that takes them up to its capacity, system status after the start (cEMI without transport layer, EMI 1Eh); only in the EMI executable: system status after a PEI_Switch.req (the two requests of knxd end without transport layer, the normal mode switches it on again, Busmonitor mode, a too short request changes nothing) |
| `src/test_pending_data_request.cpp` | `[PendingDataRequest]` in both executables: a L_Data.req is stored while the send buffer of the bus is busy and processed once when it and `ftFrameOut` are free, a further L_Data.req gets no ACK while the stored one cannot go (send buffer busy or a frame held), one that comes when the stored one can go is stored after it (its ACK first), the stored one waits while a frame is being received, after a decision to store the store always takes the new one, the longest L_Data.req (cEMI L 255, EMI L 24) is copied completely and a frame without message code is accepted as before, a repetition of the stored L_Data.req is not stored again, other messages (M_PropRead.req, EMI PEI_Identify.req) are accepted meanwhile, a reset of the remote link deletes the stored L_Data.req |
