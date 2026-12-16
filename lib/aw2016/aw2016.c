// aw2016.c: Device driver for AW2016 peripheral
// Copyright (C) 2025-2026 Loneoceans,
//               2026 Selene ToyKeeper
// SPDX-License-Identifier: GPL-3.0-or-later

#include <util/delay.h>  // import _delay_ms()


////////// misc internal stuff //////////

#define AW2016_ADDR  0x64

static void aw2016_sleep ();
static void aw2016_wake ();
static void aw2016_enable_leds ();
static void aw2016_disable_leds ();

static void aw2016_set_manual_or_pattern_mode (uint8_t channel, bool animated);
static void aw2016_set_animation_mode (bool animated);
static void aw2016_set_led (uint8_t channel, uint8_t pwm);

static void aw2016_set_global_current (aw2016_current_t cur);
static void aw2016_set_rgb_calibration (uint8_t r, uint8_t g, uint8_t b);
static void aw2016_set_global_pwm (uint8_t pwm);
static void aw2016_set_rgb_pwm (uint8_t r, uint8_t g, uint8_t b);
static void aw2016_set_color_pwm (uint8_t color, uint8_t pwm);
static uint8_t aw2016_pick_range (RGB16_t color);
static uint8_t aw2016_units_to_pwm (uint16_t value, uint8_t range, uint8_t ch);
static uint8_t aw2016_fade_code (uint16_t ms, uint8_t *pwm);
static void aw2016_start ();
static void aw2016_stop ();
static void aw2016_show (RGB16_t color);
static void aw2016_show_passive (RGB16_t color);
static void aw2016_breathe (uint8_t color, uint8_t speed, uint8_t pwm);


////////// const data //////////

// current ranges, from lowest to highest
PROGMEM const uint8_t aw2016_range_current[] = {
    AW2016_5mA, AW2016_10mA, AW2016_15mA, AW2016_30mA,
};
// full scale of each current range per color (0 red, 1 green, 2 blue)
PROGMEM const uint16_t aw2016_range_units[3][4] = {
    { AW2016_RANGE_UNITS_R }, { AW2016_RANGE_UNITS_G }, { AW2016_RANGE_UNITS_B } };
#define aw2016_full(ch, range)  pgm_read_word(&aw2016_range_units[ch][range])
#define AW2016_NUM_RANGES  sizeof(aw2016_range_current)

// `8H` brightness steps, as aux ramp levels
PROGMEM const uint8_t aw2016_config_levels[] = { AW2016_CONFIG_LEVELS };


////////// TWI / I2C stuff //////////

#define TWI_ERROR  255
#define TWI_TIMEOUT  50000
#define AW2016_TWI_BAUD  400000
#define TWI_BAUD(F_SCL)  ((((F_CPU / F_SCL) - 10) / 2))

static uint8_t twi_read_byte (uint8_t addr, uint8_t reg);
static uint8_t twi_write (uint8_t addr, uint8_t *data, uint8_t len);
static void aw2016_write_reg (uint8_t reg, uint8_t val);


////////// external API functions //////////

inline void aw2016_hwdef_setup () {
    TWI0.MBAUD = TWI_BAUD(AW2016_TWI_BAUD);
    TWI0.MCTRLA = TWI_ENABLE_bm | TWI_SMEN_bm;  // smart mode (auto sends ACK)
    TWI0.MSTATUS = TWI_BUSSTATE_IDLE_gc;        // release bus
    aw2016_init();
}

void aw2016_init () {
    aw2016_write_reg(0x00, 0x55);  // reset internal registers
    // give the chip time to finish its reset before using it again
    // (_delay_ms() assumes full clock speed, so this takes longer while
    //  the MCU is underclocked, which is fine for a minimum delay)
    _delay_ms(5);
    aw2016_wake();

    // color balance
    // (the same for everything, so it only needs to be set after a reset;
    //  standby keeps the register values)
    aw2016_set_rgb_calibration(AW2016_ACTIVE_CAL_R,
                               AW2016_ACTIVE_CAL_G,
                               AW2016_ACTIVE_CAL_B);
    aw2016_set_global_current(AW2016_5mA);

    // default to all 3 channels as manual mode
    aw2016_set_animation_mode(false);

    aw2016_set_global_pwm(255);
    aw2016_sleep();
}

uint16_t aw2016_level_units (uint8_t level) {
    if (! level) level = 1;
    if (level > RAMP_SIZE) level = RAMP_SIZE;
    return get_level_auxrgb(level);
}

uint8_t aw2016_next_level (uint8_t level, uint8_t lowest) {
    uint8_t first = 0;
    for (uint8_t i = 0;  i < sizeof(aw2016_config_levels);  i ++) {
        uint8_t step = pgm_read_byte(aw2016_config_levels + i);
        if (step < lowest) continue;
        if (! first) first = step;
        if (step > level) return step;
    }
    return first;  // wrap around
}


////////// common auxrgb API stuff //////////

// set a color and brightness in "passive" auxrgb mode
// power: 0b00BBGGRR
void aw2016_set_auxrgb_power (uint8_t power) {
    // off / low / high per color, at the user's standby brightness
    // (passive mode is for off/low/high output like standby aux;
    //  aux channels and POVD use active PWM mode instead)
    uint16_t lo = aw2016_level_units(cfg.aw2016_level_lo);
    uint16_t hi = aw2016_level_units(cfg.aw2016_level_hi);
    uint16_t units[] = { 0, lo, hi, hi };
    RGB16_t color;
    color.r = units[(power     ) & 0x03];
    color.g = units[(power >> 2) & 0x03];
    color.b = units[(power >> 4) & 0x03];
    aw2016_show_passive(color);
}

void aw2016_enable_auxrgb_pwm () {
    aw2016_start();
    // the current range gets set by aw2016_set_auxrgb_pwm()
    aw2016_is_pwm_mode = 1;
}

// leave active PWM mode: LEDs off, chip goes to standby
// (no software reset needed: whatever uses the chip next sets up the
//  registers it needs after waking it up, and per the datasheet, standby
//  keeps the register values and only allows writing RSTR and GCR1)
void aw2016_disable_auxrgb_pwm () {
    if (! aw2016_is_pwm_mode) return;  // nothing to do
    aw2016_stop();  // also clears aw2016_is_pwm_mode
}

void aw2016_set_auxrgb_pwm (RGB16_t color) {
    if (! aw2016_is_pwm_mode) { enable_auxrgb_pwm(); }
    aw2016_show(color);
}


////////// misc internal stuff //////////

// A brightness up to about 1.2 % above a range's full scale still uses that
// range, at full PWM: a level just above a range limit then shows steady
// instead of at about half duty cycle on the next range.  (Neighboring aux
// ramp levels differ by more than that, so they still look different.)
#define AW2016_RANGE_SLACK(full)  (((full) >> 7) + ((full) >> 8))

// pick the lowest current range which can show every color of 'color'
// (lower current means higher PWM duty cycle, which flickers less)
static uint8_t aw2016_pick_range (RGB16_t color) {
    uint16_t v[3] = { color.r, color.g, color.b };
    uint8_t range;
    for (range = 0;  range < (AW2016_NUM_RANGES - 1);  range ++) {
        uint8_t fits = 1;
        for (uint8_t ch = 0;  ch < 3;  ch ++) {  // every color must fit
            uint16_t full = aw2016_full(ch, range);
            if (v[ch] > full + AW2016_RANGE_SLACK(full)) fits = 0;
        }
        if (fits) break;
    }
    return range;
}

// convert aw2016 units to PWM (0..255, rounded) for a current range
static uint8_t aw2016_units_to_pwm (uint16_t value, uint8_t range, uint8_t ch) {
    uint16_t full = aw2016_full(ch, range);
    if (value > full) value = full;
    return ((uint32_t)value * 255 + (full >> 1)) / full;
}

// end any animation, and wake the chip with its LEDs enabled but dark
static void aw2016_start () {
    if (aw2016_animation_running) aw2016_init();
    if (! aw2016_is_awake) {
        aw2016_wake();
        aw2016_set_global_pwm(0);  // ensure no rgb blip before turning on
        aw2016_enable_leds();
    }
}

// LEDs off, chip goes to standby
static void aw2016_stop () {
    aw2016_set_global_pwm(0);
    aw2016_disable_leds();
    aw2016_sleep();
}

// show a color, in aw2016 units, in "passive" mode
// (passive mode uses the chip the same way as active PWM mode,
//  so switching needs no reconfiguration)
static void aw2016_show_passive (RGB16_t color) {
    if (aw2016_animation_running) aw2016_init();
    aw2016_is_pwm_mode = 0;
    if (! (color.r | color.g | color.b)) {  // off: go to standby
        if (aw2016_is_awake) aw2016_stop();
        return;
    }
    aw2016_start();
    aw2016_show(color);
}

// show a color, in aw2016 units, on an awake chip with LEDs enabled
static void aw2016_show (RGB16_t color) {
    // the lowest range which can show every channel
    uint8_t range = aw2016_pick_range(color);

    // scale each channel to the chosen range (its own full scale)
    uint8_t r = aw2016_units_to_pwm(color.r, range, 0);
    uint8_t g = aw2016_units_to_pwm(color.g, range, 1);
    uint8_t b = aw2016_units_to_pwm(color.b, range, 2);

    uint8_t old_range = aw2016_active_range;
    uint8_t current = pgm_read_byte(aw2016_range_current + range);

    if (range == old_range) {  // same range, only PWM changes
        aw2016_set_rgb_pwm(r, g, b);
    }
    else if (old_range >= AW2016_NUM_RANGES) {  // range unknown
        aw2016_set_global_pwm(0);  // avoid a flash while reconfiguring
        aw2016_set_global_current(current);
        aw2016_set_rgb_pwm(r, g, b);
    }
    // changing range takes several I2C writes, so do them in an order
    // which can only make the LEDs dimmer for a moment, never brighter
    else if (range > old_range) {  // more current: reduce PWM first
        aw2016_set_rgb_pwm(r, g, b);
        aw2016_set_global_current(current);
    }
    else {  // less current: reduce current first
        aw2016_set_global_current(current);
        aw2016_set_rgb_pwm(r, g, b);
    }

    aw2016_active_range = range;
}

// chip enters standby mode of 10uA
static void aw2016_sleep () {
    aw2016_write_reg(0x01, 0x00);
    aw2016_is_awake = 0;
    aw2016_animation_running = 0;
    aw2016_is_pwm_mode = 0;
    aw2016_active_range = AW2016_RANGE_NONE;
}

// chip exits standby mode
static void aw2016_wake () {
    aw2016_write_reg(0x01, 0x01);
    aw2016_is_awake = 1;
}

// enables all leds, with linear PWM (LCTR bit 3, EXP: 1 = linear)
// (the default "exponential" mode is a coarse piecewise-linear curve:
//  PWM p shows like linear p/2 below 128, p-64 below 192, and 2p-256 above,
//  measured; all brightness math here assumes linear PWM)
static void aw2016_enable_leds () { aw2016_write_reg(0x30, 0x0F); }

// disables all leds but leaves chip awake
static void aw2016_disable_leds () { aw2016_write_reg(0x30, 0x00); }

// animated = false : disable animation, true: enable animation
void aw2016_set_animation_mode (bool animated) {
    for (uint8_t i=0; i<3; i++)
        aw2016_set_manual_or_pattern_mode(i, animated);
}

// set individual pattern mode for each RGB channel
void aw2016_set_manual_or_pattern_mode (uint8_t channel, bool animated) {
    uint8_t reg;
    reg = twi_read_byte(AW2016_ADDR, 0x31 + channel);
    if (animated) {  // animations on
        reg |= (1 << 4);   // set bit 4
    } else {  // animations off
        reg &= ~(1 << 4);  // clear bit 4
    }
    aw2016_write_reg(0x31 + channel, reg);
}

// sets pwm of a single channel
void aw2016_set_led (uint8_t channel, uint8_t pwm) {
    aw2016_write_reg(0x34 + channel, pwm);
}

#define AW2016_REG_GCR2 0x04
// set the global current limit from 5mA to 30mA
static void aw2016_set_global_current (aw2016_current_t cur) {
    uint8_t reg;
    // read the current value of GCR2
    reg = twi_read_byte(AW2016_ADDR, AW2016_REG_GCR2);
    // clear bits 1:0 (mask 0b11111100)
    reg &= ~0x03;
    // insert new setting into bits 1:0
    reg |= (uint8_t)cur;
    // write back
    aw2016_write_reg(AW2016_REG_GCR2, reg);
}

// adjust the color balance and power, with values of 0 to 15 per color
static void aw2016_set_rgb_calibration (uint8_t r, uint8_t g, uint8_t b) {
    // get register values
    uint8_t reg_r = twi_read_byte(AW2016_ADDR, 0x31 + AW_R_CH);
    uint8_t reg_g = twi_read_byte(AW2016_ADDR, 0x31 + AW_G_CH);
    uint8_t reg_b = twi_read_byte(AW2016_ADDR, 0x31 + AW_B_CH);

    // replace lower 4 bits with new value
    reg_r = (reg_r & 0xf0) | (r & 0x0f);
    reg_g = (reg_g & 0xf0) | (g & 0x0f);
    reg_b = (reg_b & 0xf0) | (b & 0x0f);

    // save new register values
    aw2016_write_reg(0x31 + AW_R_CH, reg_r);
    aw2016_write_reg(0x31 + AW_G_CH, reg_g);
    aw2016_write_reg(0x31 + AW_B_CH, reg_b);
}

// sets all RGB channels to the same PWM value
static void aw2016_set_global_pwm (uint8_t pwm) {
    for (uint8_t i=0; i<3; i++) aw2016_set_led(i, pwm);
}

// sets PWM values for each color
static void aw2016_set_rgb_pwm (uint8_t r, uint8_t g, uint8_t b) {
    aw2016_set_led(AW_R_CH, r);
    aw2016_set_led(AW_G_CH, g);
    aw2016_set_led(AW_B_CH, b);
}

// sets the colors in 'color' (0b00BBGGRR, any bit of a color) to 'pwm',
// and the others to 0
static void aw2016_set_color_pwm (uint8_t color, uint8_t pwm) {
    aw2016_set_rgb_pwm((color & 0b000011) ? pwm : 0,
                       (color & 0b001100) ? pwm : 0,
                       (color & 0b110000) ? pwm : 0);
}


////////// animations //////////

#define aw2016_pattern_is_breathing(p)  (((p) >= aux_aw2016_breathing_e) \
                                         && ((p) <= aux_aw2016_breathing_heavy_e))

uint8_t *aw2016_pattern_setting (uint8_t pattern) {
    if ((pattern == aux_high_e)
        || (pattern == aux_aw2016_breathing_heavy_e)
        #ifdef TICK_DURING_STANDBY
        || (pattern == aux_blinking_e)  // its bright frames are "high"
        #endif
       ) return &cfg.aw2016_level_hi;
    // low, normal and fast breathing, and the other blink patterns
    // (whose frames are all "low")
    return &cfg.aw2016_level_lo;
}

// how a breathing pattern runs on the chip
typedef struct {
    uint8_t range;  // current range (index into aw2016_range_current[])
    uint8_t pwm;    // peak PWM
    uint8_t speed;  // rise/fall time (high nibble) and off time (low nibble)
} aw2016_breathing_t;

// Breathing patterns: peak brightness, rise/fall time, and off time
// (off time as a T2/T4 register setting, see aw2016_fade_ms[]).
// normal: 1/4 of standby low, 1.54 s rise/fall, 1.04 s off
#define AW2016_BREATHING_FADE_MS        1538  // setting 0xA (3100 ms) at PWM 127
#define AW2016_BREATHING_OFF            0x6
// fast: standby low, 0.13 s rise/fall, 1.6 s off
#define AW2016_FAST_BREATHING_FADE_MS    130
#define AW2016_FAST_BREATHING_OFF       0x7
// (a fast breath needs some brightness to be seen at all)
#define AW2016_FAST_BREATHING_MIN         62  // aw2016 units
// heavy: standby high, 1.6 s rise/fall, 0.77 s off
#define AW2016_HEAVY_BREATHING_FADE_MS  1600
#define AW2016_HEAVY_BREATHING_OFF      0x5

// Set up a breathing pattern from the user's brightness setting, and return
// its peak brightness in aw2016 units.
// The chip shortens rise/fall times at low peak PWM, so dim settings breathe
// at the dimmest peak which still has the full rise/fall time.
static uint16_t aw2016_breathing_setup (uint8_t pattern, aw2016_breathing_t *b) {
    uint16_t peak = aw2016_level_units(*aw2016_pattern_setting(pattern));
    uint16_t fade_ms;
    uint8_t off_time;
    switch (pattern) {
        case aux_aw2016_breathing_e:
            peak >>= 2;
            fade_ms = AW2016_BREATHING_FADE_MS;
            off_time = AW2016_BREATHING_OFF;
            break;
        case aux_aw2016_breathing_fast_e:
            if (peak < AW2016_FAST_BREATHING_MIN) peak = AW2016_FAST_BREATHING_MIN;
            fade_ms = AW2016_FAST_BREATHING_FADE_MS;
            off_time = AW2016_FAST_BREATHING_OFF;
            break;
        default:  // aux_aw2016_breathing_heavy_e
            fade_ms = AW2016_HEAVY_BREATHING_FADE_MS;
            off_time = AW2016_HEAVY_BREATHING_OFF;
            break;
    }
    // breathing uses one PWM for all its channels: scaled with green's ranges
    RGB16_t pk = { peak, peak, peak };
    b->range = aw2016_pick_range(pk);
    b->pwm = aw2016_units_to_pwm(peak, b->range, 1);
    b->speed = (aw2016_fade_code(fade_ms, &b->pwm) << 4) | off_time;
    // the peak actually shown (aw2016_fade_code() may have raised the PWM)
    uint16_t full = aw2016_full(1, b->range);
    return ((uint32_t)b->pwm * full + 127) / 255;
}

uint16_t aw2016_pattern_peak (uint8_t pattern) {
    if (aw2016_pattern_is_breathing(pattern)) {
        aw2016_breathing_t b;
        return aw2016_breathing_setup(pattern, &b);
    }
    return aw2016_level_units(*aw2016_pattern_setting(pattern));
}

void aw2016_pattern_level_step (uint8_t pattern) {
    uint8_t *setting = aw2016_pattern_setting(pattern);
    uint16_t before = aw2016_pattern_peak(pattern);
    uint16_t peak = before;
    // (dim steps can look the same in a breathing pattern, so skip those)
    for (uint8_t i = 0;  (peak == before) && (i < sizeof(aw2016_config_levels));  i ++) {
        *setting = aw2016_next_level(*setting, 0);
        peak = aw2016_pattern_peak(pattern);
    }
    // preview: steady white at the pattern's peak brightness
    RGB16_t white = { peak, peak, peak };
    aw2016_show_passive(white);
}

void aw2016_animation_do (uint8_t pattern, uint8_t color) {
    // don't interrupt if animation is already correct
    if ((pattern == aw2016_animation_running)
        && (color == aw2016_animation_color)) return;

    // start from a reset chip, also when changing patterns (so the old
    // pattern can't show at the new pattern's current for a moment)
    if (pattern != aw2016_animation_running) {
        aw2016_init();
        aw2016_wake();
    }

    aw2016_breathing_t b;
    aw2016_breathing_setup(pattern, &b);

    // update pattern
    if (pattern != aw2016_animation_running) {
        aw2016_set_global_current(pgm_read_byte(aw2016_range_current + b.range));
        aw2016_breathe(color, b.speed, b.pwm);
    }
    // update color but not pattern
    else {
        aw2016_set_color_pwm(color, b.pwm);
    }

    aw2016_animation_running = pattern;
    aw2016_animation_color = color;
}

// time settings (rise/fall T1/T3, off T2/T4) in ms, per the datasheet
#define AW2016_FADE_MS_MAX  8300
PROGMEM const uint16_t aw2016_fade_ms[] = {
    40, 130, 260, 380, 510, 770, 1040, 1600,
    2100, 2600, 3100, 4200, 5200, 6200, 7300, AW2016_FADE_MS_MAX,
};
#define AW2016_FADE_CODE_MAX  (sizeof(aw2016_fade_ms) / sizeof(aw2016_fade_ms[0]) - 1)

// Pick the rise/fall time setting for a fade of 'ms' up to PWM '*pwm'.
// The chip scales rise/fall times by PWM/256, so low peaks fade faster.
// If even the longest setting is too fast, raise the peak PWM (brighter)
// just enough to keep the timing.
static uint8_t aw2016_fade_code (uint16_t ms, uint8_t *pwm) {
    uint16_t min_pwm = ((uint32_t)ms * 256 + AW2016_FADE_MS_MAX - 1) / AW2016_FADE_MS_MAX;
    if (min_pwm > 255) min_pwm = 255;
    if (*pwm < min_pwm) *pwm = min_pwm;
    // register time which gives 'ms' at this PWM
    uint16_t want = (uint32_t)ms * 256 / *pwm;
    uint8_t code;
    for (code = 0;  code < AW2016_FADE_CODE_MAX;  code ++) {
        uint16_t t = pgm_read_word(aw2016_fade_ms + code);
        if (t >= want) {
            // pick the closer one of this and the previous setting
            if (code && ((want - pgm_read_word(aw2016_fade_ms + code - 1))
                         < (t - want))) code --;
            break;
        }
    }
    return code;
}

// start the chip's breathing pattern, on the colors in 'color'
static void aw2016_breathe (uint8_t color, uint8_t speed, uint8_t pwm) {
    // animations must be off during setup
    aw2016_set_animation_mode(false);

    // enable/disable color channels to breathe in correct color
    aw2016_set_color_pwm(color, pwm);

    // rise = speed & 0xf0, hold up = 0
    uint8_t t1t2 = speed & 0b11110000;
    // fall = speed & 0xf0, hold down = speed & 0x0f
    uint8_t t3t4 = speed;

    // set T1/T2, T3/T4, T0/Repeat
    for (uint8_t i = 0;  i < 3;  i ++) {
        aw2016_write_reg(0x37 + (i * 3), t1t2);
        aw2016_write_reg(0x38 + (i * 3), t3t4);
        aw2016_write_reg(0x39 + (i * 3), 0x00);
    }

    // start the animation
    aw2016_set_animation_mode(true);
    aw2016_enable_leds();
}


////////// TWI / I2C stuff //////////

static uint8_t twi_read_byte (uint8_t addr, uint8_t reg) {
    uint16_t timeout;

    // START + slave addr (write)
    TWI0.MADDR = (addr << 1) | 0;   // LSB=0 for WRITE

    timeout = TWI_TIMEOUT;
    while (!(TWI0.MSTATUS & (TWI_WIF_bm | TWI_RIF_bm))) {
        if (! (--timeout)) return TWI_ERROR;
    }
    if (TWI0.MSTATUS & TWI_RXACK_bm) return TWI_ERROR; // NACK

    // send register address
    TWI0.MDATA = reg;

    timeout = TWI_TIMEOUT;
    while (!(TWI0.MSTATUS & TWI_WIF_bm)) {
        if (! (--timeout)) return TWI_ERROR;
    }
    if (TWI0.MSTATUS & TWI_RXACK_bm) return TWI_ERROR;

    // repeated START + slave addr (read)
    TWI0.MADDR = (addr << 1) | 1;   // LSB=1 for READ

    timeout = TWI_TIMEOUT;
    while (!(TWI0.MSTATUS & (TWI_WIF_bm | TWI_RIF_bm))) {
        if (! (--timeout)) return TWI_ERROR;
    }
    if (TWI0.MSTATUS & TWI_RXACK_bm) return TWI_ERROR;

    // read 1 byte
    timeout = TWI_TIMEOUT;
    while (!(TWI0.MSTATUS & TWI_RIF_bm)) {
        if (! (--timeout)) return TWI_ERROR;
    }

    uint8_t result = TWI0.MDATA;

    // last byte, send NACK + STOP
    TWI0.MCTRLB = TWI_ACKACT_bm | TWI_MCMD_STOP_gc;

    return result;
}

static uint8_t twi_write (uint8_t addr, uint8_t *data, uint8_t len) {
    TWI0.MADDR = (addr << 1);                   // send address (write)
    while (! (TWI0.MSTATUS & TWI_WIF_bm));      // wait for write interrupt flag
    if (TWI0.MSTATUS & TWI_RXACK_bm) return TWI_ERROR;  // NACK received
    for (uint8_t i = 0; i < len; i++)
    {
        TWI0.MDATA = data[i];
        while (! (TWI0.MSTATUS & TWI_WIF_bm));  // wait
        if (TWI0.MSTATUS & TWI_RXACK_bm) return TWI_ERROR;
    }
    TWI0.MCTRLB = TWI_MCMD_STOP_gc;             // send stop
    return 0;                                   // success
}

static void aw2016_write_reg (uint8_t reg, uint8_t val) {
    uint8_t buf[2] = { reg, val };
    twi_write(AW2016_ADDR, buf, 2);
}

