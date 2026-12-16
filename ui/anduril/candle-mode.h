// candle-mode.h: Candle mode for Anduril.
// Copyright (C) 2017-2023 Selene ToyKeeper
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#ifndef CANDLE_AMPLITUDE
#define CANDLE_AMPLITUDE 25
#endif

#ifdef USE_CANDLE_RELATIVE_FLICKER
// each unit of amplitude dims the light by a fixed fraction here, so the
// depth grows exponentially with it: larger values would dip almost to off
#if CANDLE_AMPLITUDE > 30
#undef CANDLE_AMPLITUDE
#define CANDLE_AMPLITUDE 30
#endif
// default brightness: the top of the flicker (on average about as bright as
// the fixed-step flicker's default, which is the bottom of its flicker)
#ifndef CANDLE_DEFAULT_LEVEL
#define CANDLE_DEFAULT_LEVEL 37
#endif
// brightest setting on the main LEDs (on average about as bright as the
// fixed-step flicker at its top; aux channels go up to the ramp ceiling)
#ifndef CANDLE_MAX_SETTING
#define CANDLE_MAX_SETTING (MAX_LEVEL-22)
#endif
// lowest level a dip may reach on the main LEDs: on lights with several
// power paths (like the Lume drivers), above the first one, whose steps are
// much steeper than the rest of the ramp (the model below doesn't fit them,
// so dips there would look like jumps)
#ifndef CANDLE_DIP_FLOOR
#ifdef LED_PATH2_PIN_LEVEL_MIN
#define CANDLE_DIP_FLOOR LED_PATH2_PIN_LEVEL_MIN
#else
#define CANDLE_DIP_FLOOR 1
#endif
#endif
// ramp shape for the flicker depth (see candle_level()): light ~
// (level + c)^p, fitted to the Lume10's ramps; usual ramps are close.
// Main LEDs: c = 30, p = 6.05; a dip step is 1/p of one level at level 24.
#ifndef CANDLE_RAMP_C
#define CANDLE_RAMP_C  30
#endif
#ifndef CANDLE_DIP_STEP
#define CANDLE_DIP_STEP  251  // 256 * exp(-1 / 54)
#endif
// aux RGB ramp of the aw2016 lights: c = 1, p = 1.62
#ifndef CANDLE_AUX_RAMP_C
#define CANDLE_AUX_RAMP_C  1
#endif
#ifndef CANDLE_AUX_DIP_STEP
#define CANDLE_AUX_DIP_STEP  239  // 256 * exp(-0.112 / 1.62)
#endif
#else
// default brightness: the bottom of the flicker
#ifndef CANDLE_DEFAULT_LEVEL
#define CANDLE_DEFAULT_LEVEL 24
#endif
#endif

uint8_t candle_mode_state(Event event, uint16_t arg);
// moved to fsm-misc.c because it's also used for tint ramping power correction
//uint8_t triangle_wave(uint8_t phase);

