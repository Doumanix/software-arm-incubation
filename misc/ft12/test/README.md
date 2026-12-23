# Unit tests of the ft12

Host build (x64, Linux or Windows with MinGW) against the sblib repository, its `Catch` is the test framework. The
FT1.2 protocol functions (`../src/ft12_protocol.cpp`) have no hardware access, so the CPU emulation of the sblib is not
needed.

```sh
cmake --workflow --preset test-x64                     # configure, build and run (Debug)
./cmake-build/x64/Debug/ft12-test_x64 "[ft12_protocol]" # by tag
```

Presets: configure `x64`, build `debug-x64`/`release-x64`, test `test-debug-x64`/`test-release-x64`. The sblib
repository is the folder `software-arm-lib` next to the apps repository, as for the application; another one is set
with `SB_PATH_TO_SBLIB_REPO`.

| File | Tests |
| --- | --- |
| `src/test_ft12_protocol.cpp` | `[ft12_protocol]` control field in both directions, checks of a variable frame (checksum, length, end) and of a fixed frame, frame count bit after the ACK of a repeated frame and at the repeat limit, L_Data.con (L 14, 24) held back until the service of the sent L_Data.ind ends with its ACK or at the repeat limit, ACK of a repetition while a frame is held, repetition recognised until the reset of the link (`Ft12ReceiveState`), ACK time-out from the end of the frame (L 14, 24), DFC bit of the status response, no ACK for a REQ_STATUS and ACK for a SEND_RESET |
