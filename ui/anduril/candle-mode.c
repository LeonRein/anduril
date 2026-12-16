// candle-mode.c: Candle mode for Anduril.
// Copyright (C) 2017-2023 Selene ToyKeeper
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "anduril/candle-mode.h"

#ifdef USE_SUNSET_TIMER
#include "anduril/sunset-timer.h"
#endif

#ifdef USE_CANDLE_RELATIVE_FLICKER
// The flicker dims the light by the same fraction at every brightness.
// (The fixed-step flicker adds a fixed number of ramp levels instead; but a
// level is a much bigger step at the bottom of the ramp than at the top, so
// it flickers strongly when dim and hardly at all when bright, and aux LEDs,
// with their flatter ramp, barely flicker.)
// A ramp is modeled as light ~ (level + c)^p.  Each unit of "add" (0 to about
// CANDLE_AMPLITUDE) dims the light by the same factor, exp(-k), with k the
// size of one ramp level at level 24 of the main LED ramp (where both kinds
// of flicker match).  On that model, that is (level + c) times exp(-k / p)
// per unit: the "dip step" (of 256), applied add times.

// the brightest setting: the ramp ceiling on aux channels (full aux
// brightness), else CANDLE_MAX_SETTING
static uint8_t candle_max() {
    #ifdef USE_AUXRGB_RAMPED_CHANNELS
    if (channel_is_aux(channel_mode)) return ramp_get_ceil();
    #endif
    return CANDLE_MAX_SETTING;
}

// top: brightness setting (the top of the flicker), add: how far to dip
static inline uint8_t candle_level(uint8_t top, uint8_t add) {
    uint8_t c = CANDLE_RAMP_C;
    uint8_t m = CANDLE_DIP_STEP;
    uint8_t low = CANDLE_DIP_FLOOR;
    #ifdef USE_AUXRGB_RAMPED_CHANNELS
    if (channel_is_aux(channel_mode)) {
        // aux: a flatter ramp
        c = CANDLE_AUX_RAMP_C;
        m = CANDLE_AUX_DIP_STEP;
        low = 1;
    }
    #endif
    // (the setting is shared by all channels, so it may be above this one's)
    uint8_t max = candle_max();
    if (top > max) top = max;
    if (low > top) low = top;
    // 8-bit fraction (256 = 1), rounded, so all the math fits in 16 bits
    // (unsigned: up to 256 * 251 and 165 * 256); within about 3 % of exp()
    uint16_t g = 256;
    while (add--) g = (g * m + 128) >> 8;
    int16_t level = (int16_t)(((uint16_t)(top + c) * g + 128) >> 8) - c;
    if (level < low) level = low;
    return level;
}
#endif

uint8_t candle_mode_state(Event event, uint16_t arg) {
    static int8_t ramp_direction = 1;
    #ifdef USE_CANDLE_RELATIVE_FLICKER
    // the brightness setting is the top of the flicker (it dims from there)
    #define MAX_CANDLE_LEVEL candle_max()
    #else
    #define MAX_CANDLE_LEVEL (MAX_LEVEL-CANDLE_AMPLITUDE-15)
    #endif
    static uint8_t candle_wave1 = 0;
    static uint8_t candle_wave2 = 0;
    static uint8_t candle_wave3 = 0;
    static uint8_t candle_wave2_speed = 0;
    // these should add up to 100
    #define CANDLE_WAVE1_MAXDEPTH 30
    #define CANDLE_WAVE2_MAXDEPTH 45
    #define CANDLE_WAVE3_MAXDEPTH 25
    static const uint8_t candle_wave1_depth = CANDLE_WAVE1_MAXDEPTH * CANDLE_AMPLITUDE / 100;
    static uint8_t candle_wave2_depth       = CANDLE_WAVE2_MAXDEPTH * CANDLE_AMPLITUDE / 100;
    static uint8_t candle_wave3_depth       = CANDLE_WAVE3_MAXDEPTH * CANDLE_AMPLITUDE / 100;
    static uint8_t candle_mode_brightness = CANDLE_DEFAULT_LEVEL;

    #ifdef USE_SUNSET_TIMER
    // let the candle "burn out" and shut itself off
    // if the user told it to
    // cache this in case it changes when the timer is called
    uint8_t sunset_active = sunset_timer;
    // while 5H is held, stay steady at the brightness setting (after the
    // flicker's EV_tick in each tick), so its blinks start from there
    if (event == EV_click5_hold) {
        uint8_t max = MAX_CANDLE_LEVEL;
        set_level((candle_mode_brightness > max) ? max : candle_mode_brightness);
    }
    // clock tick
    sunset_timer_state(event, arg);
    // if the timer just expired, shut off
    if (sunset_active  &&  (! sunset_timer)) {
        set_state(off_state, 0);
        return EVENT_HANDLED;
    }
    #endif  // ifdef USE_SUNSET_TIMER


    if (event == EV_enter_state) {
        ramp_direction = 1;
        return EVENT_HANDLED;
    }
    #ifdef USE_SUNSET_TIMER
    // 2 clicks: cancel timer
    else if (event == EV_2clicks) {
        // parent state just rotated through strobe/flasher modes,
        // so cancel timer...  in case any time was left over from earlier
        sunset_timer = 0;
        return EVENT_HANDLED;
    }
    #endif  // ifdef USE_SUNSET_TIMER
    // hold: change brightness (brighter)
    else if (event == EV_click1_hold) {
        uint8_t max = MAX_CANDLE_LEVEL;
        #ifdef USE_CANDLE_RELATIVE_FLICKER
        // (another channel may have left it higher than this one allows)
        if (candle_mode_brightness > max) candle_mode_brightness = max;
        #endif
        // ramp away from extremes
        if (! arg) {
            if (candle_mode_brightness >= max) { ramp_direction = -1; }
            else if (candle_mode_brightness <= 1) { ramp_direction = 1; }
        }
        // change brightness, but not too far
        candle_mode_brightness += ramp_direction;
        if (candle_mode_brightness < 1) candle_mode_brightness = 1;
        else if (candle_mode_brightness > max) candle_mode_brightness = max;
        return EVENT_HANDLED;
    }
    // reverse ramp direction on hold release
    else if (event == EV_click1_hold_release) {
        ramp_direction = -ramp_direction;
        return EVENT_HANDLED;
    }
    // click, hold: change brightness (dimmer)
    else if (event == EV_click2_hold) {
        ramp_direction = 1;
        #ifdef USE_CANDLE_RELATIVE_FLICKER
        // (another channel may have left it higher than this one allows)
        uint8_t max = MAX_CANDLE_LEVEL;
        if (candle_mode_brightness > max) candle_mode_brightness = max;
        #endif
        if (candle_mode_brightness > 1)
            candle_mode_brightness --;
        return EVENT_HANDLED;
    }
    // clock tick: animate candle brightness
    else if (event == EV_tick) {
        // un-reverse after 1 second
        if (arg == AUTO_REVERSE_TIME) ramp_direction = 1;

        // 3-oscillator synth for a relatively organic pattern
        uint8_t add;
        add = ((triangle_wave(candle_wave1) * candle_wave1_depth) >> 8)
            + ((triangle_wave(candle_wave2) * candle_wave2_depth) >> 8)
            + ((triangle_wave(candle_wave3) * candle_wave3_depth) >> 8);
        #ifdef USE_CANDLE_RELATIVE_FLICKER
        uint16_t brightness = candle_level(candle_mode_brightness, add);
        #else
        uint16_t brightness = candle_mode_brightness + add;
        #endif

        // self-timer dims the light during the final minute
        #ifdef USE_SUNSET_TIMER
        if (1 == sunset_timer) {
            brightness = brightness
                         * ((TICKS_PER_MINUTE>>5) - (sunset_ticks>>5))
                         / (TICKS_PER_MINUTE>>5);
        }
        #endif  // ifdef USE_SUNSET_TIMER

        set_level(brightness);

        // wave1: slow random LFO
        // TODO: make wave slower and more erratic?
        if ((arg & 1) == 0) candle_wave1 += pseudo_rand() & 1;
        // wave2: medium-speed erratic LFO
        candle_wave2 += candle_wave2_speed;
        // wave3: erratic fast wave
        candle_wave3 += pseudo_rand() % 37;
        // S&H on wave2 frequency to make it more erratic
        if ((pseudo_rand() & 0b00111111) == 0)
            candle_wave2_speed = pseudo_rand() % 13;
        // downward sawtooth on wave2 depth to simulate stabilizing
        if ((candle_wave2_depth > 0) && ((pseudo_rand() & 0b00111111) == 0))
            candle_wave2_depth --;
        // random sawtooth retrigger
        if (pseudo_rand() == 0) {
            // random amplitude
            //candle_wave2_depth = 2 + (pseudo_rand() % ((CANDLE_WAVE2_MAXDEPTH * CANDLE_AMPLITUDE / 100) - 2));
            candle_wave2_depth = pseudo_rand() % (CANDLE_WAVE2_MAXDEPTH * CANDLE_AMPLITUDE / 100);
            //candle_wave3_depth = 5;
            candle_wave2 = 0;
        }
        // downward sawtooth on wave3 depth to simulate stabilizing
        if ((candle_wave3_depth > 2) && ((pseudo_rand() & 0b00011111) == 0))
            candle_wave3_depth --;
        if ((pseudo_rand() & 0b01111111) == 0)
            // random amplitude
            //candle_wave3_depth = 2 + (pseudo_rand() % ((CANDLE_WAVE3_MAXDEPTH * CANDLE_AMPLITUDE / 100) - 2));
            candle_wave3_depth = pseudo_rand() % (CANDLE_WAVE3_MAXDEPTH * CANDLE_AMPLITUDE / 100);
        return EVENT_HANDLED;
    }
    return EVENT_NOT_HANDLED;
}

