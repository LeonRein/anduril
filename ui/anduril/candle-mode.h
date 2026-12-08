// candle-mode.h: Candle mode for Anduril.
// Copyright (C) 2017-2023 Selene ToyKeeper
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#ifndef CANDLE_AMPLITUDE
#define CANDLE_AMPLITUDE 25
#endif

#ifdef USE_CANDLE_RELATIVE_FLICKER
// the flicker depth grows exponentially with the amplitude here, so larger
// values (tuned for the old fixed-levels flicker) would dip almost to off
#if CANDLE_AMPLITUDE > 30
#define CANDLE_AMP 30
#else
#define CANDLE_AMP CANDLE_AMPLITUDE
#endif
// default brightness: the top of the flicker (about as bright on average as
// the old default, 24 at the bottom of the flicker)
#ifndef CANDLE_DEFAULT_LEVEL
#define CANDLE_DEFAULT_LEVEL 37
#endif
// brightest setting on the main LEDs (about as bright on average as the old
// flicker at its top; aux channels go up to the ramp ceiling, full aux)
#ifndef CANDLE_MAX_LEVEL
#define CANDLE_MAX_LEVEL (MAX_LEVEL-22)
#endif
// lowest level a dip may reach on the main LEDs (e.g. above a much steeper
// bottom part of the ramp, which the model below doesn't fit)
#ifndef CANDLE_DIP_FLOOR
#define CANDLE_DIP_FLOOR 1
#endif
// ramp shape for the flicker depth (see candle_level() in candle-mode.c):
// light ~ (level + c)^p, fitted to the Fireflies Lume10's ramps (other ramps
// of the usual shape are close).  Main LEDs: c = 30, p = 6.05, so one level
// at level 24 is k = p / (24 + c) = 0.112 (11.9 % more light), and the dip
// step is exp(-k / p) = exp(-1 / 54), as a fraction of 256.
#ifndef CANDLE_RAMP_C
#define CANDLE_RAMP_C  30
#endif
#ifndef CANDLE_DIP_STEP
#define CANDLE_DIP_STEP  251  // 256 * exp(-1 / 54)
#endif
// aux RGB ramp (aw2016 units over levels stretched to the ramp ceiling):
// c = 1, p = 1.62, so the dip step is exp(-0.112 / 1.62)
#ifndef CANDLE_AUX_RAMP_C
#define CANDLE_AUX_RAMP_C  1
#endif
#ifndef CANDLE_AUX_DIP_STEP
#define CANDLE_AUX_DIP_STEP  239  // 256 * exp(-0.112 / 1.62)
#endif
#else
#define CANDLE_AMP CANDLE_AMPLITUDE
// default brightness: the bottom of the flicker
#ifndef CANDLE_DEFAULT_LEVEL
#define CANDLE_DEFAULT_LEVEL 24
#endif
#endif

uint8_t candle_mode_state(Event event, uint16_t arg);
// (USE_CANDLE_STEADY_BLINK: see config-default.h)
#if defined(USE_CANDLE_STEADY_BLINK) && !defined(USE_SUNSET_TIMER)
#undef USE_CANDLE_STEADY_BLINK  // (its only blink is the sunset timer's)
#endif
#ifdef USE_CANDLE_STEADY_BLINK
extern uint8_t candle_mode_brightness;
#endif
// moved to fsm-misc.c because it's also used for tint ramping power correction
//uint8_t triangle_wave(uint8_t phase);

