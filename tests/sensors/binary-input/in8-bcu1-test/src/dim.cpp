/*
 *  dim.cpp - Test the 8in dimmer functions
 *
 *  Copyright (c) 2014 Martin Glück <martin@mangari.org>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "protocol.h"
#include "in8.h"
#include "app_in8.h"
#include "catch.hpp"
#include "sblib/timer.h"
// >>> TC:input_as_dimmer_locking
// Date: 2014-07-17 13:08:23.914454

/* Code for test case input_as_dimmer_locking */
static void input_as_dimmer_locking_eepromSetup(void)
{
    // >>> EEPROM INIT
    // Date: 2014-07-17 13:08:23.914454
    // Assoc Table (0x193):
    //    1 ( 1/0/30) <->  0 (dim switch 1.1      ) @ 0x194
    //    2 ( 1/0/31) <->  1 (dim switch 2.1      ) @ 0x196
    //    3 ( 1/0/32) <->  2 (dim switch 3.1      ) @ 0x198
    //    4 ( 1/0/33) <->  3 (dim switch 4.1      ) @ 0x19A
    //    5 ( 1/0/34) <->  4 (dim switch 5.1      ) @ 0x19C
    //    6 ( 1/0/35) <->  5 (dim switch 6.1      ) @ 0x19E
    //    7 ( 1/0/36) <->  6 (generic 7.1         ) @ 0x1A0
    //    8 ( 1/0/37) <->  7 (generic 8.1         ) @ 0x1A2
    //    9 ( 1/0/38) <->  8 (dim 1.2             ) @ 0x1A4
    //   10 ( 1/0/39) <->  9 (dim 2.2             ) @ 0x1A6
    //   11 ( 1/0/40) <-> 10 (dim 3.2             ) @ 0x1A8
    //   12 ( 1/0/41) <-> 11 (dim 4.2             ) @ 0x1AA
    //   13 ( 1/0/42) <-> 12 (dim 5.2             ) @ 0x1AC
    //   14 ( 1/0/43) <-> 13 (dim 6.2             ) @ 0x1AE
    //   15 ( 1/0/44) <-> 14 (generic 7.2         ) @ 0x1B0
    //   16 ( 1/0/45) <-> 15 (generic 8.2         ) @ 0x1B2
    //   17 ( 1/0/50) <-> 16 (dim lock 1          ) @ 0x1B4
    //   18 ( 1/0/51) <-> 17 (dim lock 2          ) @ 0x1B6
    //   19 ( 1/0/52) <-> 18 (dim lock 3          ) @ 0x1B8
    //   20 ( 1/0/53) <-> 19 (dim lock 4          ) @ 0x1BA
    //   21 ( 1/0/54) <-> 20 (dim lock 5          ) @ 0x1BC
    //   22 ( 1/0/55) <-> 21 (dim lock 6          ) @ 0x1BE
    //   23 ( 1/0/56) <-> 22 (generic lock 7      ) @ 0x1C0
    //   24 ( 1/0/57) <-> 23 (generic lock 8      ) @ 0x1C2
    // Address Table (0x116):
    //   ( 0)   1.1.1 @ 0x117
    //   ( 1)  1/0/30 @ 0x119
    //   ( 2)  1/0/31 @ 0x11B
    //   ( 3)  1/0/32 @ 0x11D
    //   ( 4)  1/0/33 @ 0x11F
    //   ( 5)  1/0/34 @ 0x121
    //   ( 6)  1/0/35 @ 0x123
    //   ( 7)  1/0/36 @ 0x125
    //   ( 8)  1/0/37 @ 0x127
    //   ( 9)  1/0/38 @ 0x129
    //   (10)  1/0/39 @ 0x12B
    //   (11)  1/0/40 @ 0x12D
    //   (12)  1/0/41 @ 0x12F
    //   (13)  1/0/42 @ 0x131
    //   (14)  1/0/43 @ 0x133
    //   (15)  1/0/44 @ 0x135
    //   (16)  1/0/45 @ 0x137
    //   (17)  1/0/50 @ 0x139
    //   (18)  1/0/51 @ 0x13B
    //   (19)  1/0/52 @ 0x13D
    //   (20)  1/0/53 @ 0x13F
    //   (21)  1/0/54 @ 0x141
    //   (22)  1/0/55 @ 0x143
    //   (23)  1/0/56 @ 0x145
    //   (24)  1/0/57 @ 0x147
    // Com Object table (0x149):
    //   ( 0) dim switch 1.1       <6D, 4F, 00> @ 0x14B (1.001:Switch)
    //   ( 1) dim switch 2.1       <6E, 4F, 00> @ 0x14E (1.001:Switch)
    //   ( 2) dim switch 3.1       <6F, 4F, 00> @ 0x151 (1.001:Switch)
    //   ( 3) dim switch 4.1       <70, 4F, 00> @ 0x154 (1.001:Switch)
    //   ( 4) dim switch 5.1       <71, 4F, 00> @ 0x157 (1.001:Switch)
    //   ( 5) dim switch 6.1       <72, 4F, 00> @ 0x15A (1.001:Switch)
    //   ( 6) generic 7.1          <73, 4F, 00> @ 0x15D (1.001:Switch)
    //   ( 7) generic 8.1          <74, 4F, 00> @ 0x160 (1.001:Switch)
    //   ( 8) dim 1.2              <75, 4F, 03> @ 0x163 (3.007:Control_Dimming)
    //   ( 9) dim 2.2              <76, 4F, 03> @ 0x166 (3.007:Control_Dimming)
    //   (10) dim 3.2              <77, 4F, 03> @ 0x169 (3.007:Control_Dimming)
    //   (11) dim 4.2              <78, 4F, 03> @ 0x16C (3.007:Control_Dimming)
    //   (12) dim 5.2              <79, 4F, 03> @ 0x16F (3.007:Control_Dimming)
    //   (13) dim 6.2              <7A, 4F, 03> @ 0x172 (3.007:Control_Dimming)
    //   (14) generic 7.2          <7B, 4F, 00> @ 0x175 (1.001:Switch)
    //   (15) generic 8.2          <7C, 4F, 00> @ 0x178 (1.001:Switch)
    //   (16) dim lock 1           <7D, 17, 00> @ 0x17B (1.001:Switch)
    //   (17) dim lock 2           <7E, 17, 00> @ 0x17E (1.001:Switch)
    //   (18) dim lock 3           <7F, 17, 00> @ 0x181 (1.001:Switch)
    //   (19) dim lock 4           <80, 17, 00> @ 0x184 (1.001:Switch)
    //   (20) dim lock 5           <81, 17, 00> @ 0x187 (1.001:Switch)
    //   (21) dim lock 6           <82, 17, 00> @ 0x18A (1.001:Switch)
    //   (22) generic lock 7       <83, 17, 00> @ 0x18D (1.001:Switch)
    //   (23) generic lock 8       <84, 17, 00> @ 0x190 (1.001:Switch)
    (*bcuUnderTest->userEeprom)[0x100] = 0x00;
    (*bcuUnderTest->userEeprom)[0x101] = 0x00;
    (*bcuUnderTest->userEeprom)[0x102] = 0x00;
    (*bcuUnderTest->userEeprom)[0x103] = 0x04;
    (*bcuUnderTest->userEeprom)[0x104] = 0x00;
    (*bcuUnderTest->userEeprom)[0x105] = 0x54;
    (*bcuUnderTest->userEeprom)[0x106] = 0x70;
    (*bcuUnderTest->userEeprom)[0x107] = 0x02;
    (*bcuUnderTest->userEeprom)[0x108] = 0x00;
    (*bcuUnderTest->userEeprom)[0x109] = 0x00;
    (*bcuUnderTest->userEeprom)[0x10A] = 0x00;
    (*bcuUnderTest->userEeprom)[0x10B] = 0x00;
    (*bcuUnderTest->userEeprom)[0x10C] = 0x00;
    (*bcuUnderTest->userEeprom)[0x10D] = 0x00;
    (*bcuUnderTest->userEeprom)[0x10E] = 0x00;
    (*bcuUnderTest->userEeprom)[0x10F] = 0x00;
    (*bcuUnderTest->userEeprom)[0x110] = 0x00;
    (*bcuUnderTest->userEeprom)[0x111] = 0x93;
    (*bcuUnderTest->userEeprom)[0x112] = 0x49;
    (*bcuUnderTest->userEeprom)[0x113] = 0x00;
    (*bcuUnderTest->userEeprom)[0x114] = 0x00;
    (*bcuUnderTest->userEeprom)[0x115] = 0x00;
    (*bcuUnderTest->userEeprom)[0x116] = 0x18;
    (*bcuUnderTest->userEeprom)[0x117] = 0x11;
    (*bcuUnderTest->userEeprom)[0x118] = 0x01;
    (*bcuUnderTest->userEeprom)[0x119] = 0x08;
    (*bcuUnderTest->userEeprom)[0x11A] = 0x1E;
    (*bcuUnderTest->userEeprom)[0x11B] = 0x08;
    (*bcuUnderTest->userEeprom)[0x11C] = 0x1F;
    (*bcuUnderTest->userEeprom)[0x11D] = 0x08;
    (*bcuUnderTest->userEeprom)[0x11E] = 0x20;
    (*bcuUnderTest->userEeprom)[0x11F] = 0x08;
    (*bcuUnderTest->userEeprom)[0x120] = 0x21;
    (*bcuUnderTest->userEeprom)[0x121] = 0x08;
    (*bcuUnderTest->userEeprom)[0x122] = 0x22;
    (*bcuUnderTest->userEeprom)[0x123] = 0x08;
    (*bcuUnderTest->userEeprom)[0x124] = 0x23;
    (*bcuUnderTest->userEeprom)[0x125] = 0x08;
    (*bcuUnderTest->userEeprom)[0x126] = 0x24;
    (*bcuUnderTest->userEeprom)[0x127] = 0x08;
    (*bcuUnderTest->userEeprom)[0x128] = 0x25;
    (*bcuUnderTest->userEeprom)[0x129] = 0x08;
    (*bcuUnderTest->userEeprom)[0x12A] = 0x26;
    (*bcuUnderTest->userEeprom)[0x12B] = 0x08;
    (*bcuUnderTest->userEeprom)[0x12C] = 0x27;
    (*bcuUnderTest->userEeprom)[0x12D] = 0x08;
    (*bcuUnderTest->userEeprom)[0x12E] = 0x28;
    (*bcuUnderTest->userEeprom)[0x12F] = 0x08;
    (*bcuUnderTest->userEeprom)[0x130] = 0x29;
    (*bcuUnderTest->userEeprom)[0x131] = 0x08;
    (*bcuUnderTest->userEeprom)[0x132] = 0x2A;
    (*bcuUnderTest->userEeprom)[0x133] = 0x08;
    (*bcuUnderTest->userEeprom)[0x134] = 0x2B;
    (*bcuUnderTest->userEeprom)[0x135] = 0x08;
    (*bcuUnderTest->userEeprom)[0x136] = 0x2C;
    (*bcuUnderTest->userEeprom)[0x137] = 0x08;
    (*bcuUnderTest->userEeprom)[0x138] = 0x2D;
    (*bcuUnderTest->userEeprom)[0x139] = 0x08;
    (*bcuUnderTest->userEeprom)[0x13A] = 0x32;
    (*bcuUnderTest->userEeprom)[0x13B] = 0x08;
    (*bcuUnderTest->userEeprom)[0x13C] = 0x33;
    (*bcuUnderTest->userEeprom)[0x13D] = 0x08;
    (*bcuUnderTest->userEeprom)[0x13E] = 0x34;
    (*bcuUnderTest->userEeprom)[0x13F] = 0x08;
    (*bcuUnderTest->userEeprom)[0x140] = 0x35;
    (*bcuUnderTest->userEeprom)[0x141] = 0x08;
    (*bcuUnderTest->userEeprom)[0x142] = 0x36;
    (*bcuUnderTest->userEeprom)[0x143] = 0x08;
    (*bcuUnderTest->userEeprom)[0x144] = 0x37;
    (*bcuUnderTest->userEeprom)[0x145] = 0x08;
    (*bcuUnderTest->userEeprom)[0x146] = 0x38;
    (*bcuUnderTest->userEeprom)[0x147] = 0x08;
    (*bcuUnderTest->userEeprom)[0x148] = 0x39;
    (*bcuUnderTest->userEeprom)[0x149] = 0x18;
    (*bcuUnderTest->userEeprom)[0x14A] = 0x61;
    (*bcuUnderTest->userEeprom)[0x14B] = 0x6D;
    (*bcuUnderTest->userEeprom)[0x14C] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x14D] = 0x00;
    (*bcuUnderTest->userEeprom)[0x14E] = 0x6E;
    (*bcuUnderTest->userEeprom)[0x14F] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x150] = 0x00;
    (*bcuUnderTest->userEeprom)[0x151] = 0x6F;
    (*bcuUnderTest->userEeprom)[0x152] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x153] = 0x00;
    (*bcuUnderTest->userEeprom)[0x154] = 0x70;
    (*bcuUnderTest->userEeprom)[0x155] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x156] = 0x00;
    (*bcuUnderTest->userEeprom)[0x157] = 0x71;
    (*bcuUnderTest->userEeprom)[0x158] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x159] = 0x00;
    (*bcuUnderTest->userEeprom)[0x15A] = 0x72;
    (*bcuUnderTest->userEeprom)[0x15B] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x15C] = 0x00;
    (*bcuUnderTest->userEeprom)[0x15D] = 0x73;
    (*bcuUnderTest->userEeprom)[0x15E] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x15F] = 0x00;
    (*bcuUnderTest->userEeprom)[0x160] = 0x74;
    (*bcuUnderTest->userEeprom)[0x161] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x162] = 0x00;
    (*bcuUnderTest->userEeprom)[0x163] = 0x75;
    (*bcuUnderTest->userEeprom)[0x164] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x165] = 0x03;
    (*bcuUnderTest->userEeprom)[0x166] = 0x76;
    (*bcuUnderTest->userEeprom)[0x167] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x168] = 0x03;
    (*bcuUnderTest->userEeprom)[0x169] = 0x77;
    (*bcuUnderTest->userEeprom)[0x16A] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x16B] = 0x03;
    (*bcuUnderTest->userEeprom)[0x16C] = 0x78;
    (*bcuUnderTest->userEeprom)[0x16D] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x16E] = 0x03;
    (*bcuUnderTest->userEeprom)[0x16F] = 0x79;
    (*bcuUnderTest->userEeprom)[0x170] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x171] = 0x03;
    (*bcuUnderTest->userEeprom)[0x172] = 0x7A;
    (*bcuUnderTest->userEeprom)[0x173] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x174] = 0x03;
    (*bcuUnderTest->userEeprom)[0x175] = 0x7B;
    (*bcuUnderTest->userEeprom)[0x176] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x177] = 0x00;
    (*bcuUnderTest->userEeprom)[0x178] = 0x7C;
    (*bcuUnderTest->userEeprom)[0x179] = 0x4F;
    (*bcuUnderTest->userEeprom)[0x17A] = 0x00;
    (*bcuUnderTest->userEeprom)[0x17B] = 0x7D;
    (*bcuUnderTest->userEeprom)[0x17C] = 0x17;
    (*bcuUnderTest->userEeprom)[0x17D] = 0x00;
    (*bcuUnderTest->userEeprom)[0x17E] = 0x7E;
    (*bcuUnderTest->userEeprom)[0x17F] = 0x17;
    (*bcuUnderTest->userEeprom)[0x180] = 0x00;
    (*bcuUnderTest->userEeprom)[0x181] = 0x7F;
    (*bcuUnderTest->userEeprom)[0x182] = 0x17;
    (*bcuUnderTest->userEeprom)[0x183] = 0x00;
    (*bcuUnderTest->userEeprom)[0x184] = 0x80;
    (*bcuUnderTest->userEeprom)[0x185] = 0x17;
    (*bcuUnderTest->userEeprom)[0x186] = 0x00;
    (*bcuUnderTest->userEeprom)[0x187] = 0x81;
    (*bcuUnderTest->userEeprom)[0x188] = 0x17;
    (*bcuUnderTest->userEeprom)[0x189] = 0x00;
    (*bcuUnderTest->userEeprom)[0x18A] = 0x82;
    (*bcuUnderTest->userEeprom)[0x18B] = 0x17;
    (*bcuUnderTest->userEeprom)[0x18C] = 0x00;
    (*bcuUnderTest->userEeprom)[0x18D] = 0x83;
    (*bcuUnderTest->userEeprom)[0x18E] = 0x17;
    (*bcuUnderTest->userEeprom)[0x18F] = 0x00;
    (*bcuUnderTest->userEeprom)[0x190] = 0x84;
    (*bcuUnderTest->userEeprom)[0x191] = 0x17;
    (*bcuUnderTest->userEeprom)[0x192] = 0x00;
    (*bcuUnderTest->userEeprom)[0x193] = 0x18;
    (*bcuUnderTest->userEeprom)[0x194] = 0x01;
    (*bcuUnderTest->userEeprom)[0x195] = 0x00;
    (*bcuUnderTest->userEeprom)[0x196] = 0x02;
    (*bcuUnderTest->userEeprom)[0x197] = 0x01;
    (*bcuUnderTest->userEeprom)[0x198] = 0x03;
    (*bcuUnderTest->userEeprom)[0x199] = 0x02;
    (*bcuUnderTest->userEeprom)[0x19A] = 0x04;
    (*bcuUnderTest->userEeprom)[0x19B] = 0x03;
    (*bcuUnderTest->userEeprom)[0x19C] = 0x05;
    (*bcuUnderTest->userEeprom)[0x19D] = 0x04;
    (*bcuUnderTest->userEeprom)[0x19E] = 0x06;
    (*bcuUnderTest->userEeprom)[0x19F] = 0x05;
    (*bcuUnderTest->userEeprom)[0x1A0] = 0x07;
    (*bcuUnderTest->userEeprom)[0x1A1] = 0x06;
    (*bcuUnderTest->userEeprom)[0x1A2] = 0x08;
    (*bcuUnderTest->userEeprom)[0x1A3] = 0x07;
    (*bcuUnderTest->userEeprom)[0x1A4] = 0x09;
    (*bcuUnderTest->userEeprom)[0x1A5] = 0x08;
    (*bcuUnderTest->userEeprom)[0x1A6] = 0x0A;
    (*bcuUnderTest->userEeprom)[0x1A7] = 0x09;
    (*bcuUnderTest->userEeprom)[0x1A8] = 0x0B;
    (*bcuUnderTest->userEeprom)[0x1A9] = 0x0A;
    (*bcuUnderTest->userEeprom)[0x1AA] = 0x0C;
    (*bcuUnderTest->userEeprom)[0x1AB] = 0x0B;
    (*bcuUnderTest->userEeprom)[0x1AC] = 0x0D;
    (*bcuUnderTest->userEeprom)[0x1AD] = 0x0C;
    (*bcuUnderTest->userEeprom)[0x1AE] = 0x0E;
    (*bcuUnderTest->userEeprom)[0x1AF] = 0x0D;
    (*bcuUnderTest->userEeprom)[0x1B0] = 0x0F;
    (*bcuUnderTest->userEeprom)[0x1B1] = 0x0E;
    (*bcuUnderTest->userEeprom)[0x1B2] = 0x10;
    (*bcuUnderTest->userEeprom)[0x1B3] = 0x0F;
    (*bcuUnderTest->userEeprom)[0x1B4] = 0x11;
    (*bcuUnderTest->userEeprom)[0x1B5] = 0x10;
    (*bcuUnderTest->userEeprom)[0x1B6] = 0x12;
    (*bcuUnderTest->userEeprom)[0x1B7] = 0x11;
    (*bcuUnderTest->userEeprom)[0x1B8] = 0x13;
    (*bcuUnderTest->userEeprom)[0x1B9] = 0x12;
    (*bcuUnderTest->userEeprom)[0x1BA] = 0x14;
    (*bcuUnderTest->userEeprom)[0x1BB] = 0x13;
    (*bcuUnderTest->userEeprom)[0x1BC] = 0x15;
    (*bcuUnderTest->userEeprom)[0x1BD] = 0x14;
    (*bcuUnderTest->userEeprom)[0x1BE] = 0x16;
    (*bcuUnderTest->userEeprom)[0x1BF] = 0x15;
    (*bcuUnderTest->userEeprom)[0x1C0] = 0x17;
    (*bcuUnderTest->userEeprom)[0x1C1] = 0x16;
    (*bcuUnderTest->userEeprom)[0x1C2] = 0x18;
    (*bcuUnderTest->userEeprom)[0x1C3] = 0x17;
    (*bcuUnderTest->userEeprom)[0x1C4] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1C5] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1C6] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1C7] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1C8] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1C9] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1CA] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1CB] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1CC] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1CD] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1CE] = 0x22;
    (*bcuUnderTest->userEeprom)[0x1CF] = 0x22;
    (*bcuUnderTest->userEeprom)[0x1D0] = 0x22;
    (*bcuUnderTest->userEeprom)[0x1D1] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1D2] = 0x14;
    (*bcuUnderTest->userEeprom)[0x1D3] = 0x1E;
    (*bcuUnderTest->userEeprom)[0x1D4] = 0x11;
    (*bcuUnderTest->userEeprom)[0x1D5] = 0x08;
    (*bcuUnderTest->userEeprom)[0x1D6] = 0x13;
    (*bcuUnderTest->userEeprom)[0x1D7] = 0x08;
    (*bcuUnderTest->userEeprom)[0x1D8] = 0x85;
    (*bcuUnderTest->userEeprom)[0x1D9] = 0x99;
    (*bcuUnderTest->userEeprom)[0x1DA] = 0x58;
    (*bcuUnderTest->userEeprom)[0x1DB] = 0x88;
    (*bcuUnderTest->userEeprom)[0x1DC] = 0x05;
    (*bcuUnderTest->userEeprom)[0x1DD] = 0x2A;
    (*bcuUnderTest->userEeprom)[0x1DE] = 0x80;
    (*bcuUnderTest->userEeprom)[0x1DF] = 0x08;
    (*bcuUnderTest->userEeprom)[0x1E0] = 0x05;
    (*bcuUnderTest->userEeprom)[0x1E1] = 0x39;
    (*bcuUnderTest->userEeprom)[0x1E2] = 0xC8;
    (*bcuUnderTest->userEeprom)[0x1E3] = 0x08;
    (*bcuUnderTest->userEeprom)[0x1E4] = 0x05;
    (*bcuUnderTest->userEeprom)[0x1E5] = 0x48;
    (*bcuUnderTest->userEeprom)[0x1E6] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1E7] = 0x08;
    (*bcuUnderTest->userEeprom)[0x1E8] = 0x05;
    (*bcuUnderTest->userEeprom)[0x1E9] = 0x1C;
    (*bcuUnderTest->userEeprom)[0x1EA] = 0x18;
    (*bcuUnderTest->userEeprom)[0x1EB] = 0x08;
    (*bcuUnderTest->userEeprom)[0x1EC] = 0x0A;
    (*bcuUnderTest->userEeprom)[0x1ED] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1EE] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1EF] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F0] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F1] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F2] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F3] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F4] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F5] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F6] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F7] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F8] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1F9] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1FA] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1FB] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1FC] = 0x00;
    (*bcuUnderTest->userEeprom)[0x1FD] = 0x01;
    (*bcuUnderTest->userEeprom)[0x1FE] = 0x30;
    (*bcuUnderTest->userEeprom)[0x1FF] = 0x00;
    // <<< EEPROM INIT
}

static Telegram tel_input_as_dimmer_locking[] =
{
// check bus return telegram
/*   1 */   {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // Bus return action for channel 1
/*   2 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x1E, 0xE1, 0x00, 0x80}}
          // Bus return action for channel 2
/*   3 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x1F, 0xE1, 0x00, 0x81}}

// Test channel 2
/*   4 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x33, 0xE1, 0x00, 0x81}}
/*   5 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock ON -> send ON
/*   6 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x1F, 0xE1, 0x00, 0x81}}
/*   7 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x33, 0xE1, 0x00, 0x80}}
/*   8 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock OFF -> send OFF
/*   9 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x1F, 0xE1, 0x00, 0x80}}
/*  10 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x33, 0xE1, 0x00, 0x81}}
/*  11 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock ON -> send ON
/*  12 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x1F, 0xE1, 0x00, 0x81}}
/*  13 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x33, 0xE1, 0x00, 0x80}}
/*  14 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock OFF -> send OFF
/*  15 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x1F, 0xE1, 0x00, 0x80}}

// Test channel 3
          // Inverted -> 0 lock on, 1 -> lock off
/*  16 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x34, 0xE1, 0x00, 0x80}}
/*  17 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock ON -> send OFF
/*  18 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x20, 0xE1, 0x00, 0x80}}
/*  19 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x34, 0xE1, 0x00, 0x81}}
/*  20 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock off -> no reaction
/*  21 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // Inverted -> 0 lock on, 1 -> lock off
/*  22 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x34, 0xE1, 0x00, 0x80}}
/*  23 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock ON -> send OFF
/*  24 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x20, 0xE1, 0x00, 0x80}}
/*  25 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x34, 0xE1, 0x00, 0x81}}
/*  26 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock off -> no reaction
/*  27 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}

// Test channel 4
/*  28 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x35, 0xE1, 0x00, 0x81}}
/*  29 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock ON -> toggle value
/*  30 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x21, 0xE1, 0x00, 0x81}}
/*  31 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x35, 0xE1, 0x00, 0x80}}
/*  32 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock off -> no reaction
/*  33 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
/*  34 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x35, 0xE1, 0x00, 0x81}}
/*  35 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock ON -> toggle value
/*  36 */ , {TEL_TX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x01, 0x08, 0x21, 0xE1, 0x00, 0x80}}
/*  37 */ , {TEL_RX         ,    8,  0,  0, (StepFunction *) _loop               ,
             {0xBC, 0x11, 0x14, 0x08, 0x35, 0xE1, 0x00, 0x80}}
/*  38 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
          // After lock off -> no reaction
/*  39 */ , {TIMER_TICK     ,    0,  0,  0, (StepFunction *) _loop               , {}}
, {END}
};
static Test_Case input_as_dimmer_locking_tc = 
{
  "IN8 - Dimmer locking"
, 0x0004, 0x7054, 02
, 17952 // power-on delay
, input_as_dimmer_locking_eepromSetup
, _afterSetup
, (StateFunction *) NULL
, (TestCaseState *) &_refState
, (TestCaseState *) &_stepState
, tel_input_as_dimmer_locking
};

TEST_CASE_METHOD(In8TestFixture, "IN8 - Dimmer locking","[APP][IN8][DIM][LOCKING]")
{
  executeTestOnBcu(&bcu, &input_as_dimmer_locking_tc);
}
// <<< TC:input_as_dimmer_locking
