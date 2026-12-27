set(FT12_SRC
    src/app_main.cpp
    src/bcu_ft12.h
    src/bcu_ft12.cpp
    src/config.h
    src/cr_cpp_config.cpp
    src/cr_startup_lpc11xx.cpp
    src/debug_handler.cpp
    src/debug_handler.h
    src/ft12_protocol.cpp
    src/ft12_protocol.h
    src/pending_data_request.cpp
    src/pending_data_request.h
)
# cEMI mode (build option FT12_CEMI in CMakeLists.txt)
if(FT12_CEMI)
    list(APPEND FT12_SRC
        src/cemi_frame.cpp
        src/cemi_frame.h
        src/indication_queue.cpp
        src/indication_queue.h
    )
endif()