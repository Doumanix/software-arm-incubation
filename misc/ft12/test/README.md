# Unit tests of the ft12

Host build (x64, Linux or Windows with MinGW) against the sblib repository, its `Catch` is the test framework. The
FT1.2 protocol functions (`../src/ft12_protocol.cpp`) and `PendingDataRequest` (`../src/pending_data_request.cpp`) have
no hardware access, so the CPU emulation of the sblib is not needed. `ft12-test_x64` builds them as for the image
`ft12_arm`, `ft12-test-cemi_x64` as for the image `ft12_cemi_arm` (`FT12_CEMI`, `SBLIB_MAX_APDU_LENGTH=254`).

```sh
cmake --workflow --preset test-x64                     # configure, build and run (Debug)
./cmake-build/x64/Debug/ft12-test_x64 "[ft12_protocol]" # by tag
./cmake-build/x64/Debug/ft12-test-cemi_x64          # as for the image ft12_cemi_arm
```

Presets: configure `x64`, build `debug-x64`/`release-x64`, test `test-debug-x64`/`test-release-x64`. The sblib
repository is the folder `software-arm-lib` next to the apps repository, as for the application; another one is set
with `SB_PATH_TO_SBLIB_REPO`.

| File | Tests |
| --- | --- |
| `src/test_cemi_frame.cpp` | `[CemiFrame]` only in `ft12-test-cemi_x64`: L_Data.ind from standard and extended frames (APDU 15, 16, 244), hop count 0, 6 and 7 and the address type in both directions in standard and extended frames, priority system, normal and urgent in both directions and the repeat flag of a frame from the bus, a frame with APDU 245 or a wrong length is discarded and counted, L_Data.req to standard and extended frames (format by length), L_Data.con, additional information skipped, LTE and wrong length, M_Reset and PID_COMM_MODE |
| `src/test_ft12_protocol.cpp` | `[ft12_protocol]` control field in both directions, checks of a variable frame (checksum, length, end) and of a fixed frame, frame count bit after the ACK of a repeated frame and at the repeat limit, L_Data.con (L 14, 24) held back until the service of the sent L_Data.ind ends with its ACK or at the repeat limit, ACK of a repetition while a frame is held, repetition recognised until the reset of the link (`Ft12ReceiveState`), ACK time-out from the end of the frame (L 14, 24), DFC bit of the status response, no ACK for a REQ_STATUS and ACK for a SEND_RESET, system status after a PEI_Switch.req (the two requests of knxd end without transport layer, the normal mode switches it on again, Busmonitor mode, a too short request changes nothing), system status after the start (EMI 1Eh, cEMI 9Ah without transport layer), the longest variable frame (L 24, with `FT12_CEMI` L 255); only with `FT12_CEMI`: frame parts that fit into the transmit buffer (frames of 20, 127, 128 and 261 octets), octets received while the transmit buffer waits (same frames) and a receive buffer of 256 octets that takes them |
| `src/test_pending_data_request.cpp` | `[PendingDataRequest]` a L_Data.req is stored while the send buffer of the bus is busy and processed once when it and `ftFrameOut` are free, a further L_Data.req gets no ACK while the stored one cannot go (send buffer busy or a frame held), one that comes when the stored one can go is stored after it (its ACK first), the stored one waits while a frame is being received, after a decision to store the store always takes the new one, the longest L_Data.req (L 24) is copied completely and a frame without message code is accepted as before, a repetition of the stored L_Data.req is not stored again, other messages (PEI_Identify.req) are accepted meanwhile, a reset of the remote link deletes the stored L_Data.req, only SEND_UDAT with a valid FCB is stored |
