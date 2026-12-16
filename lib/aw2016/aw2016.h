// aw2016.h: Device driver for AW2016 peripheral
// Copyright (C) 2025 - 2026 Loneoceans
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdint.h>
#include <avr/pgmspace.h>  // for PROGMEM


////////// defs and types //////////

// if you #include this file, assume you're using this chip and this code
#define USE_AW2016

// rgb channel numbers (different per build target)
#define AW_R_CH  1
#define AW_G_CH  0
#define AW_B_CH  2

// active (PWM) modes use 16-bit "aw2016 units", see AW2016_UNITS_MAX below
#define RGB_BITS  16

// available aux RGB hardware power levels
// (power used at PWM=255)
typedef enum {
    AW2016_5mA  = 0b10,
    AW2016_10mA = 0b11,
    AW2016_15mA = 0b00,
    AW2016_30mA = 0b01,
} aw2016_current_t;


////////// const data //////////

// aux brightness in "aw2016 units": 1530 = 30 mA range at PWM 255
// (linear PWM, the current range is picked per color)
#define AW2016_UNITS_MAX  (6*255)

// color balance, CUR 0..15 per color
// (the usual 15:4:5 is bluish, about 14000 K; 15:6:3 is about 6700 K)
#ifndef AW2016_ACTIVE_CAL_R
#define AW2016_ACTIVE_CAL_R  15
#endif
#ifndef AW2016_ACTIVE_CAL_G
#define AW2016_ACTIVE_CAL_G   6
#endif
#ifndef AW2016_ACTIVE_CAL_B
#define AW2016_ACTIVE_CAL_B   3
#endif

// full scale of each range (5, 10, 15, 30 mA) per color, in units, at the
// balance above.  measured on a Fireflies E12, since the ranges aren't
// exactly 1:2:3:6 and nominal values make the light jump up to 9 %.
#ifndef AW2016_RANGE_UNITS_R
#define AW2016_RANGE_UNITS_R  213, 466, 726, AW2016_UNITS_MAX
#endif
#ifndef AW2016_RANGE_UNITS_G
#define AW2016_RANGE_UNITS_G  298, 581, 840, AW2016_UNITS_MAX
#endif
#ifndef AW2016_RANGE_UNITS_B
#define AW2016_RANGE_UNITS_B  255, 518, 777, AW2016_UNITS_MAX
#endif

// how the current range is configured (aw2016_active_range):
//   0..3 = index into aw2016_range_current[]
//   AW2016_RANGE_NONE = not configured yet
#define AW2016_RANGE_NONE  0xff

// Default brightness settings, as 1-based levels of the aux RGB ramp
// (PWM3_LEVELS): standby low, standby high, and POVD.
#ifndef AW2016_DEFAULT_LO
#define AW2016_DEFAULT_LO     3
#endif
#ifndef AW2016_DEFAULT_HI
#define AW2016_DEFAULT_HI    53
#endif
#ifndef AW2016_DEFAULT_POVD
#define AW2016_DEFAULT_POVD  34
#endif
// Brightness steps for `8H` (standby low / high, POVD), as aux ramp levels,
// in ascending order.  The top step is there twice (149 is only 1 % dimmer
// than 150), to make it easier to hit the top (requested by Hank).
#ifndef AW2016_CONFIG_LEVELS
#define AW2016_CONFIG_LEVELS  1, 3, 6, 10, 21, 34, 44, 53, 68, 81, 102, 126, 149, 150
#endif
// lowest `8H` brightness step for POVD
#ifndef AW2016_POVD_LEVEL_MIN
#define AW2016_POVD_LEVEL_MIN  21
#endif

// aux white: brightest mix per color temperature, in units, warmest first
// (measured like the range units; 1800 and 2000 K are as close to white
//  as red + green can get)
//   CCT (K):  1800, 2000, 2200, 2500, 2700, 3000, 3500, 4000, 5000, 6500
#ifndef AW2016_WHITE_TABLE
#define AW2016_WHITE_TABLE \
    { 1530,  397,    0 }, \
    { 1530,  493,    0 }, \
    { 1530,  580,   24 }, \
    { 1530,  693,   94 }, \
    { 1530,  761,  148 }, \
    { 1530,  854,  237 }, \
    { 1530,  986,  404 }, \
    { 1530, 1096,  585 }, \
    { 1530, 1269,  960 }, \
    { 1530, 1438, 1480 }
#endif
// default color temperature (channel mode arg): about 2700 K
// (row 4 of 0..9 is at 4 * 255 / 9 = 113.3)
#ifndef AW2016_WHITE_DEFAULT
#define AW2016_WHITE_DEFAULT  113
#endif
#define AUXRGB_WHITE_TABLE    AW2016_WHITE_TABLE
#define AUXRGB_WHITE_DEFAULT  AW2016_WHITE_DEFAULT

////////// globals //////////

uint8_t aw2016_is_awake = 0;
uint8_t aw2016_is_pwm_mode = 0;
uint8_t aw2016_animation_running = 0;
uint8_t aw2016_animation_color = 0;
// how active PWM mode is configured (see AW2016_RANGE_* above)
uint8_t aw2016_active_range = AW2016_RANGE_NONE;


////////// public API functions //////////

// call once at boot, from hwdef_setup()
inline void aw2016_hwdef_setup ();
// reset to default state
void aw2016_init ();

// brightness of a 1-based aux ramp level, in aw2016 units
// (for the user's brightness settings; out-of-range values are limited)
uint16_t aw2016_level_units (uint8_t level);
// next `8H` brightness step after 'level' (an aux ramp level),
// skipping steps below 'lowest', and wrapping around after the last one
uint8_t aw2016_next_level (uint8_t level, uint8_t lowest);

// which brightness setting (standby low or high) an aux pattern
// (aux_modes_t) shows; for blink patterns, the one of the brightest frame
uint8_t *aw2016_pattern_setting (uint8_t pattern);
// peak brightness an aux pattern shows, in aw2016 units
uint16_t aw2016_pattern_peak (uint8_t pattern);
// `8H`: change the brightness setting 'pattern' shows to the next step which
// looks different in that pattern, and preview the new peak with white aux
// (the caller saves the config)
void aw2016_pattern_level_step (uint8_t pattern);

// start or continue a breathing animation (aux_aw2016_breathing_*_e)
// color: 0b00BBGGRR, any bit of a color turns it on
void aw2016_animation_do (uint8_t pattern, uint8_t color);


////////// common auxrgb API stuff //////////

// emulate passive auxrgb
#undef set_auxrgb_power
#define set_auxrgb_power  aw2016_set_auxrgb_power
void aw2016_set_auxrgb_power (uint8_t power);

// change to active PWM mode or "passive" off/low/high mode
#define enable_auxrgb_pwm  aw2016_enable_auxrgb_pwm
#define disable_auxrgb_pwm  aw2016_disable_auxrgb_pwm
void aw2016_enable_auxrgb_pwm ();
void aw2016_disable_auxrgb_pwm ();

// set RGB values for active PWM mode
// (in aw2016 units, 0 to AW2016_UNITS_MAX per channel)
#define set_auxrgb_pwm  aw2016_set_auxrgb_pwm
void aw2016_set_auxrgb_pwm (RGB16_t color);

