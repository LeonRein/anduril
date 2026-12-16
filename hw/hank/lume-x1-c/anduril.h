// Hank Emisar/Noctigon Lume-X1-C config options for Anduril
// Copyright (C) 2017-2026 Selene ToyKeeper
//               2022-2024 Loneoceans
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// For flashlights using the Loneoceans Lume-X1-C boost driver (AVR32DD20)
// - Same firmware for 6V, 9V, or 12V configs

#define HWDEF_H  hank/lume-x1-c/hwdef.h
#define USE_AW2016
#include "hank/anduril.h"


//***************************************
//**    RAMP TABLE AND OPERATIONS      **
//***************************************

#define RAMP_SIZE 150

// top level for each "gear": 3 5 / 39 50 / 125 150

// levels 1 to 5:
//   ./bin/level_calc.py 5.2 1 5 7135 100 0.01 0.1 --pwm 2500
//   (with the last 2 values divided to fit)
#define PWM1_LEVELS_LOW \
         100, 359, 790, 588,1023
#define PWM2_LEVELS_LOW \
         V10, V10, V10, V25, V25

// levels 6 to 50:
//   ./bin/dac-scale.py 716 1023 $( ./bin/level_calc.py 4.55 1 145 7135 25 0.2 3000 --pwm 260000 | grep PWM1 | cut -d : -f 2- )
#define PWM1_LEVELS_MED \
          17,  20,  24,  28,  33,  39,  46,  53,  62,  72,  83,  96, 110, 126, 144, 163, 185, 209, 235, 265, 296, 331, 369, 410, 455, 504, 556, 613, 674, 741, 812, 888, 970, \
         433, 471, 512, 556, 603, 652, 705, 762, 821, 884, 951,1023
#define PWM2_LEVELS_MED \
         V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, \
         V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25

// levels 51 to 150:
//   ./bin/dac-scale.py -g 1 -d 1023 -m 1023 $( ./bin/level_calc.py 9 1 100 7135 27 30 1700 --pwm 2410 | grep PWM1 | cut -d : -f 2- )
#define PWM1_LEVELS_HIGH \
          26,  29,  31,  33,  36,  39,  41,  45,  48,  51,  54,  58,  61,  65,  69,  74,  78,  82,  87,  92,  97, 103, 108, 114, 120, 126, 133, 139, 147, 154, 162, 170, 178, 186, 195, 205, 214, 224, 235, 246, 257, 268, 281, 293, 306, 320, 334, 348, 363, 379, 395, 412, 429, 447, 466, 485, 505, 526, 547, 569, 592, 616, 640, 666, 692, 719, 747, 776, 806, 837, 869, 902, 937, 972,1008, \
         428, 444, 460, 477, 495, 513, 531, 551, 570, 591, 612, 634, 656, 680, 703, 728, 753, 779, 806, 834, 863, 892, 922, 953, 986
#define PWM2_LEVELS_HIGH \
         V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, V10, \
         V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25, V25

#define PWM1_LEVELS \
        PWM1_LEVELS_LOW, \
        PWM1_LEVELS_MED, \
        PWM1_LEVELS_HIGH
#define PWM2_LEVELS \
        PWM2_LEVELS_LOW, \
        PWM2_LEVELS_MED, \
        PWM2_LEVELS_HIGH

// RGB aux ramp, in aw2016 units (0 to AW2016_UNITS_MAX)
// (the aw2016 driver picks a current range automatically)
// ./bin/level_calc.py 1.6 1 150 7135 1 0.01 60 --pwm 1530
#define PWM3_LEVELS \
        1,2,3,5,7,9,11,14,17,20,24,27,31,34,38,43,47,51,56,61,66,71,76,81,87,92,98,104,110,116,122,129,135,142,148,155,162,169,177,184,191,199,206,214,222,230,238,246,254,263,271,280,289,297,306,315,324,333,343,352,362,371,381,390,400,410,420,430,441,451,461,472,482,493,504,514,525,536,547,558,570,581,592,604,615,627,639,651,663,675,687,699,711,723,736,748,761,773,786,799,812,824,837,851,864,877,890,904,917,931,944,958,972,985,999,1013,1027,1041,1056,1070,1084,1099,1113,1128,1142,1157,1172,1187,1201,1216,1231,1247,1262,1277,1292,1308,1323,1339,1354,1370,1386,1401,1417,1433,1449,1465,1481,1497,1514,1530

#define LED_PATH1_PIN_LEVEL_MIN   1
#define LED_PATH2_PIN_LEVEL_MIN   6
#define LED_PATH3_PIN_LEVEL_MIN  51

#define HALFSPEED_LEVEL     20
#define QUARTERSPEED_LEVEL  10

#define DEFAULT_LEVEL  50  // highest "medium gear" level
#define MAX_1x7135     50  // about 30 - 40 lm

#define RAMP_SMOOTH_FLOOR    4    // raised at Hank's request
#define RAMP_SMOOTH_CEIL     130

// 10 30 [50] 70 90 110 130
#define RAMP_DISCRETE_FLOOR  10
#define RAMP_DISCRETE_CEIL   130
#define RAMP_DISCRETE_STEPS  7

// 10 35 [60] 85 110
#define SIMPLE_UI_FLOOR      10
#define SIMPLE_UI_CEIL       110  // about ~12W
#define SIMPLE_UI_STEPS      5

// don't blink mid-ramp
#undef BLINK_AT_RAMP_MIDDLE

//***************************************
//**       THERMAL SETTINGS            **
//***************************************

// stop panicking at 6W (not sure of this numbers yet since it depends on the host..)
#define THERM_FASTER_LEVEL  100  // about 6W
#define MIN_THERM_STEPDOWN  60   // similar to single amc7135 in a 3V light

//***************************************
//**       AUX LEDs and MISC           **
//***************************************

// this light has three aux LED channels: R, G, B
// (and some builds tie these also to a RGB side button)
#define USE_AUX_THRESHOLD_CONFIG
#define USE_SMOOTH_POVD
#define USE_AUXRGB_LEDS_WHILE_ON  25

// show each channel while it scroll by in the menu
#define USE_CONFIG_COLORS

// blink numbers on the main LEDs by default (but allow user to change it)
#define DEFAULT_BLINK_CHANNEL  CM_MAIN

// use aux red + aux blue for police strobe
#define USE_POLICE_COLOR_STROBE_MODE
#define POLICE_STROBE_USES_AUX
#define POLICE_COLOR_STROBE_CH1        CM_AUXRED
#define POLICE_COLOR_STROBE_CH2        CM_AUXBLU


// Misc

#define PARTY_STROBE_ONTIME 1  // slow down party strobe
#define STROBE_OFF_LEVEL 1  // keep the regulator chip on between pulses

// smoother candle mode with bigger oscillations
#define CANDLE_AMPLITUDE 30  // default 25

// avr32dd20 has enough space to smooth out voltage readings
#define USE_VOLTAGE_LOWPASS

// enable long-blink as negative sign
#define USE_LONG_BLINK_FOR_NEGATIVE_SIGN

