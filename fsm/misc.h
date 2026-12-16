// fsm-misc.h: Miscellaneous function for SpaghettiMonster.
// Copyright (C) 2017-2023 Selene ToyKeeper
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef USE_DYNAMIC_UNDERCLOCKING
void auto_clock_speed();
#endif

// shortest time (in ms) the light should blink for to indicate a zero
#ifndef BLINK_ONCE_TIME
    #define BLINK_ONCE_TIME 10
#endif

// BLINK_BRIGHTNESS: level for number blinks, and how much brighter than the
// current level a single confirmation blink is (blink_once(); if that would
// go above MAX_LEVEL, it goes dark for a moment instead)
#ifndef BLINK_BRIGHTNESS
    #define BLINK_BRIGHTNESS (MAX_LEVEL/6)
#endif
// aux channels which follow the ramp are much dimmer than main LEDs, so by
// default they blink numbers at full aux brightness, and confirmation blinks
// use a bigger step: brighter from the lower half of the ramp, dark from the
// upper half
#ifdef USE_AUXRGB_RAMPED_CHANNELS
    #ifndef BLINK_BRIGHTNESS_AUX
        #define BLINK_BRIGHTNESS_AUX  MAX_LEVEL
    #endif
    #ifndef BLINK_ONCE_STEP_AUX
        #define BLINK_ONCE_STEP_AUX  (MAX_LEVEL/2)
    #endif
    // and they stay brighter or dark longer (ms): a 10 ms blink can't be
    // told apart from candle mode's flicker on these small LEDs
    #ifndef BLINK_ONCE_TIME_AUX
        #define BLINK_ONCE_TIME_AUX  100
    #endif
#endif
#if defined(USE_AUXRGB_RAMPED_CHANNELS) && defined(USE_CHANNEL_FLAGS)
    #define blink_brightness(ch)  (channel_is_aux(ch) \
                                   ? BLINK_BRIGHTNESS_AUX \
                                   : BLINK_BRIGHTNESS)
    #define blink_once_step(ch)   (channel_is_aux(ch) \
                                   ? BLINK_ONCE_STEP_AUX \
                                   : BLINK_BRIGHTNESS)
    #define blink_once_time(ch)   (channel_is_aux(ch) \
                                   ? BLINK_ONCE_TIME_AUX \
                                   : BLINK_ONCE_TIME)
#else
    #define blink_brightness(ch)  BLINK_BRIGHTNESS
    #define blink_once_step(ch)   BLINK_BRIGHTNESS
    #define blink_once_time(ch)   BLINK_ONCE_TIME
#endif

#if defined(USE_BLINK_NUM) || defined(USE_BLINK_DIGIT)
    #if defined(USE_CFG) && defined(DEFAULT_BLINK_CHANNEL)
        #define BLINK_CHANNEL cfg.blink_channel
    #elif defined(DEFAULT_BLINK_CHANNEL)
        #define BLINK_CHANNEL DEFAULT_BLINK_CHANNEL
    #endif
    uint8_t blink_digit(uint8_t num);
#endif

#ifdef USE_BLINK_NUM
//#define USE_BLINK
uint8_t blink_num(uint8_t num);
#ifdef USE_LONG_BLINK_FOR_NEGATIVE_SIGN
void blink_negative();
#endif
#endif

/*
#ifdef USE_BLINK
uint8_t blink(uint8_t num, uint8_t speed);
#endif
*/

#ifdef USE_TRIANGLE_WAVE
uint8_t triangle_wave(uint8_t phase);
#endif

