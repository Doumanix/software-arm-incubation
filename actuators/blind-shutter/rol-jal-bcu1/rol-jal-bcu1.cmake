set(ROL_JAL_BCU1_SRC
    src/app-rol-jal.cpp
    src/app-rol-jal.h
    src/app_main.cpp
    src/blind.cpp
    src/blind.h
    src/channel.cpp
    src/channel.h
    src/config.h
    src/shutter.cpp
    src/shutter.h
)

# Sources from the incubation 'common' directory (SB_COMMON_DIR),
# linked as src/hand-actuation in MCUXpresso
set(ROL_JAL_BCU1_COMMON_SRC
    hand-actuation/hand_actuation.cpp
    hand-actuation/hand_actuation.h
)
