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
