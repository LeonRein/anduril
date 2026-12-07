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

// The chip is used in a few different ways, all with the same brightness
// scale ("aw2016 units", see below) and automatic current range selection:
// - Passive (aw2016_set_auxrgb_power): off / low / high per color, at the
//   user's standby "low" and "high" brightness.
// - Animations (aw2016_animation_do): breathing patterns run by the chip,
//   at the standby brightness (see aw2016_pattern_peak()).
// - Active (aw2016_set_auxrgb_pwm): any color and brightness.  Used by aux
//   channel modes (which follow the ramp) and POVD / batt color mode.
// The user's brightness settings (standby low / high, POVD) are levels of
// the aux RGB ramp (get_level_auxrgb(), PWM3_LEVELS in the hwdef).

// available aux RGB hardware power levels
// (power used at PWM=255)
typedef enum {
    AW2016_5mA  = 0b10,
    AW2016_10mA = 0b11,
    AW2016_15mA = 0b00,
    AW2016_30mA = 0b01,
} aw2016_current_t;


////////// const data //////////

// Brightness is given in "aw2016 units", per color channel, with the color
// balance below.  AW2016_UNITS_MAX is full brightness (30 mA at PWM 255).
// The driver picks the lowest current range which can show the requested
// color, then scales the PWM values to match.  So the same brightness always
// looks the same, regardless of which current range is used, and dim colors
// use the highest PWM duty cycle possible (less flicker, finer color steps).
// The chip's PWM runs in linear mode (see aw2016_enable_leds()), so
// brightness is proportional to PWM within each range.
#define AW2016_UNITS_MAX  1530

// Full scale (PWM 255) of each current range (5, 10, 15, 30 mA), in units.
// The ranges are not exactly 1:2:3:6.  These are measured on a Fireflies E12
// (Lume10, aw2016) with a phone camera, on the green LED (used for all three
// colors), relative to 30 mA:
//   5 mA 0.1866, 10 mA 0.3695, 15 mA 0.5391  (1/6, 1/3, 1/2 nominal)
// (calibration firmware, method, and data: github.com/LeonRein/anduril-cal)
#ifndef AW2016_RANGE_UNITS
#define AW2016_RANGE_UNITS  286, 565, 825, AW2016_UNITS_MAX
#endif
// The same per color: the LEDs' own efficiency changes with the current, so
// the ratios differ per color (red gains more than green and blue at higher
// current).  A hwdef can set them per color; by default all use the values
// above.  They depend on the color balance (AW2016_ACTIVE_CAL_*), since that
// sets the actual current of each LED in each range.
#ifndef AW2016_RANGE_UNITS_R
#define AW2016_RANGE_UNITS_R  AW2016_RANGE_UNITS
#endif
#ifndef AW2016_RANGE_UNITS_G
#define AW2016_RANGE_UNITS_G  AW2016_RANGE_UNITS
#endif
#ifndef AW2016_RANGE_UNITS_B
#define AW2016_RANGE_UNITS_B  AW2016_RANGE_UNITS
#endif

// how the current range is configured (aw2016_active_range):
//   0..3 = index into aw2016_range_current[]
//   AW2016_RANGE_NONE = not configured yet
#define AW2016_RANGE_NONE  0xff

// Default brightness settings, as 1-based levels of the aux RGB ramp
// (PWM3_LEVELS).  These match the brightness of the old fixed brightness
// rows (standby low = row 2, standby high = row 8, POVD = row 6), which
// used the chip's exponential PWM mode, converted with its measured curve.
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
// in ascending order, also converted from the old rows (rows 0 and 1 are
// both below level 1).  The top step is there twice (149 is only 1 %
// dimmer than 150), to make it easier to hit the top (requested by Hank).
#ifndef AW2016_CONFIG_LEVELS
#define AW2016_CONFIG_LEVELS  1, 3, 6, 10, 21, 34, 44, 53, 68, 81, 102, 126, 149, 150
#endif
// lowest POVD brightness step (the old rows started at row 5 for POVD)
#ifndef AW2016_POVD_LEVEL_MIN
#define AW2016_POVD_LEVEL_MIN  21
#endif

// color balance (analog current per color, 0..15)
#ifndef AW2016_ACTIVE_CAL_R
#define AW2016_ACTIVE_CAL_R  15
#endif
#ifndef AW2016_ACTIVE_CAL_G
#define AW2016_ACTIVE_CAL_G   4
#endif
#ifndef AW2016_ACTIVE_CAL_B
#define AW2016_ACTIVE_CAL_B   5
#endif

// Aux white channel (set_level_auxrgb_cct() in fsm/chan-rgbaux.c): the color
// mix for each color temperature, in aw2016 units, warmest first.  Each row
// is the brightest mix at that color temperature (the strongest color at
// AW2016_UNITS_MAX), so brightness changes with the color temperature
// (relative luminance from about 0.47 at 1800 K to 1.07 at 6500 K, relative
// to the stock 15:4:5 white).  The rows are on the Planckian locus, except
// 1800 and 2000 K: red and green alone can't reach it there (Duv about -0.004
// and -0.001), and blue would only move them further away.  The channel mode arg spreads evenly over the
// rows (0 = first row, 255 = last), and interpolates linearly per color
// between them.
// The default was measured on one light only: a Fireflies E12 (Lume10), at
// its color balance 15:6:3 and range factors (hw/fireflies/lume10/anduril.h),
// from the white run of anduril-cal (github.com/LeonRein/anduril-cal,
// tools/white_table.py: the LEDs alone at that balance, mixed on the locus).  It needs a new measurement if the
// balance changes.  Other LEDs and other color balances give other colors,
// so a hwdef can set its own table, measured the same way (and
// AW2016_WHITE_DEFAULT to match).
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
// default color temperature (channel mode arg): about 2700 K in the table
// above (row 4 of 0..9 is at 4 * 255 / 9 = 113.3)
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

