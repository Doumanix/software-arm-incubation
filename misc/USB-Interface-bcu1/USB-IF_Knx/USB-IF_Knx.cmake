set(USB_IF_KNX_SRC
    inc/config.h
    inc/device_mgnt.h
    inc/emi_knx.h
    inc/prog_uart.h
    src/app_main.cpp
    src/device_mgnt.cpp
    src/emi_knx.cpp
    src/prog_uart.cpp
)

# In MCUXpresso as linked folder src/USB-IF_common (shared with USB-IF_Usb)
set(USB_IF_KNX_COMMON_SRC
    ../USB-IF_common/BufferMgr.cpp
    ../USB-IF_common/BufferMgr.h
    ../USB-IF_common/GenFifo.cpp
    ../USB-IF_common/GenFifo.h
    ../USB-IF_common/UartIf.cpp
    ../USB-IF_common/UartIf.h
    ../USB-IF_common/device_mgnt_const.h
    ../USB-IF_common/error_handler.cpp
    ../USB-IF_common/error_handler.h
    ../USB-IF_common/knxusb_const.h
)
