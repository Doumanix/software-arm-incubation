# ft12 RaspiHAT (ARM-Version) 

This is an application that uses the [SBLib](https://selfbus.org) to emulate a KNX ft1.2 device with a Raspberry Pi.

## [PCB RPi-HAT_BUS-Controller](https://github.com/selfbus/hardware-merged/tree/main/modules/rpi_ft12_interface_hat/rpi_ft12_interface_hat_v0.1-v0.9)

## [Wiki entry](https://selfbus.org/wiki/devices/schnittstellen/37-ft1-2-adapter-fuer-raspberry-pi)

Example command line for knxd:  
```
knxd --trace=1023 -e 2.3.240 -E 2.3.241:9 -D -R -T -S -i -B log -b ft12:/dev/ttyKNX1
```

Example /etc/knxd.ini
```
[A.tcp]
server = knxd_tcp
systemd-ignore = true

[B.ft12]
device = /dev/ttyKNX1
driver = ft12
filters = log,C.pace

[C.pace]
delay = 10
filter = pace
[debug-main]
trace-mask = 0x3ff
[debug-server]
name = mcast:knxd

[main]
addr = 2.3.240
client-addrs = 2.3.241:9
connections = server,A.tcp,B.ft12
debug = debug-main
systemd = systemd

[server]
debug = debug-server
discover = true
router = router
server = ets_router
tunnel = tunnel
```

## L_Data.req while the bus is busy

The module keeps reading the serial port while a telegram waits for the bus. One further L_Data.req is acknowledged
and stored, its L_Data.con follows when the previous telegram is on the bus. While the stored one cannot go, a further
L_Data.req gets no ACK (KNX Spec. 3.0 3/6/2 6.4.5.2) and has to be repeated. The ACK of a new frame never waits
behind the L_Data.con of the stored one. A client that waits for the L_Data.con before the next request, as knxd
does, never meets this.

## Data Link Layer mode (EMI2, PEI_Switch.req)

knxd (driver `ft12`) switches the module with a PEI_Switch.req to the Data Link Layer mode: the Network Layer is
redirected to the PEI (KNX Spec. 3.0 3/6/3 3.1.4). The module then switches its transport layer off and passes every
error-free telegram from the bus to the PC as L_Data.ind, group, broadcast and individual. Any other redirection of the
Network Layer switches the transport layer on again. System status 00h in the request keeps the system status; 90h is
the Busmonitor mode, there the module sends no acknowledge and the telegrams come as L_Data.ind as well.

## cEMI image with extended frames (build option `FT12_CEMI`)

`cmake --workflow --preset build-arm-cemi-all` builds the image `ft12_cemi_arm`: cEMI instead of EMI1/EMI2 at the
FT1.2 interface (KNX Spec. 3.0 3/6/3 chapter 4), L_Data_Extended frames in both directions and a sblib with
`SBLIB_MAX_APDU_LENGTH` 254. A FT1.2 frame then has a length of up to 255 instead of 24 (deviation from 3/6/2
6.4.3.3.1), so an APDU has up to 244 octets; a longer telegram from the bus is discarded and counted. The hop count and
the address type pass unchanged between the bus and the PC. Local device management: `M_Reset.req` is answered with
`M_Reset.ind`, the module is not restarted (deviation from 3/6/3 4.1.7.5); `PID_COMM_MODE` of the cEMI server object
reads and writes Data Link Layer, other properties are answered negatively. Without the option the image `ft12_arm` is
unchanged. knxd uses the driver `ft12cemi` for it (`driver = ft12cemi` instead of `driver = ft12`). Host tests:
`test/README.md`.

## Serial buffers of the cEMI image

A frame that does not fit into the transmit buffer of 256 octets is written in parts. Until its last part is in the
transmit buffer, loop() reads nothing: for a cEMI frame of 261 octets up to 6 octet times (3.4 ms at 19200 baud). The
ACK of a received frame does not wait in `serial.flush()`; it goes out behind the rest of a frame that is being sent,
for the longest frame up to its transmission time (150 ms). The receive buffer of the cEMI image has 256 octets and
takes what the PC sends meanwhile (`octetsReceivedWhileTransmitWaits()` in `src/ft12_protocol.h`); the EMI image
keeps 128 octets, its frames fit into the transmit buffer, and its ACK waits in `serial.flush()`.

The sblib has one receive buffer for telegrams from the bus. The cEMI image moves each received telegram into a queue
of 512 octets in every pass of loop(), also while a sent frame waits for its ACK (`src/indication_queue.h`), and
sends the oldest one as soon as no frame waits. The queue takes the longest telegram and the short ones that arrive
while it goes to the PC. If the queue is full, the telegram stays in the receive buffer and the bus drops further ones
without an acknowledge, as without the queue. The telegrams in the queue are taken from the bus but not yet at the PC;
a reset of the link (FC_SEND_RESET) deletes them.

The cEMI image starts without transport layer (system status 9Ah, `INITIAL_SYSTEM_STATUS` in `src/ft12_protocol.h`)
and passes every error-free telegram from the bus to the PC as L_Data.ind, group, broadcast and individual, like most
USB and IP interfaces. As before only broadcasts and telegrams to the own address are acknowledged. This deviates from
KNX Spec. 3.0 3/6/3 4.1.5.2.4 p.75 Note 1, which accepts without Data Link Layer filtering only group telegrams with a
GA in the group address table and individual telegrams to the own address: the module also passes group telegrams
without such an entry and individual telegrams to foreign addresses. `PID_FILTERING_MODE_SUPPORT/SELECT` is not
implemented.
