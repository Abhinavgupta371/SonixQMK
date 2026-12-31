/*
Copyright 2019 Stephen Peery

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#include QMK_KEYBOARD_H

#if defined(SIGNALRGB_SUPPORT_ENABLE) && defined(RGB_MATRIX_ENABLE)
#    include "signalrgb.h"
#    include "timer.h"
static uint16_t srgb_hold_timer;
static bool srgb_hold_pressed;
#endif

enum layer_names {
    _BASE,
    _FN,
};

enum k551_keycodes {
    K551_INS = SAFE_RANGE,
    K551_HOME,
    K551_PGUP,
    K551_DEL,
    K551_END,
    K551_PGDN,
    K551_NEXT,
    K551_PREV,
    K551_RESET,
    K551_WIN_LOCK,
};

/* Each physical row has exactly 16, 21, 21, 16, 17, 13 keys.
 * The base layer uses the standard 104-key ANSI layout.
 */
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [_BASE] = LAYOUT_fullsize_ansi(
        KC_ESC,           KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,   KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,  KC_F11,  KC_F12,     KC_PSCR, KC_SCROLL_LOCK, KC_PAUS,
        KC_GRV,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,    KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_MINS, KC_EQL,  KC_BSPC,    KC_INS,  KC_HOME, KC_PGUP,    KC_NUM_LOCK,  KC_PSLS, KC_PAST, KC_PMNS,
        KC_TAB,  KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,    KC_LBRC, KC_RBRC, KC_BSLS,    KC_DEL,  KC_END,  KC_PGDN,    KC_P7,   KC_P8,   KC_P9,   KC_PPLS,
        KC_CAPS, KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_SCLN, KC_QUOT,          KC_ENT,                                   KC_P4,   KC_P5,   KC_P6,
        KC_LSFT,          KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH,          KC_RSFT,             KC_UP,               KC_P1,   KC_P2,   KC_P3,   KC_PENT,
        KC_LCTL, KC_LGUI, KC_LALT,                            KC_SPC,                             KC_RALT, MO(_FN), KC_APP,  KC_RCTL,    KC_LEFT, KC_DOWN, KC_RGHT,    KC_P0,            KC_PDOT
    ),
    [_FN] = LAYOUT_fullsize_ansi(
        QK_BOOT,           KC_MSEL, KC_VOLD, KC_VOLU, KC_MUTE, KC_MSTP, KC_MPRV, KC_MPLY, KC_MNXT, KC_MAIL, KC_WHOM, KC_CALC, RM_TOGG, K551_RESET, K551_NEXT, K551_PREV,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, RM_SPDD, RM_SPDU, KC_WSCH, K551_INS, K551_HOME, K551_PGUP, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, K551_DEL, K551_END, K551_PGDN, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,          _______,                                   _______, _______, _______,
        _______,          _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,          _______,             RM_VALU,              _______, _______, KC_BRIU, KC_BRID,
        _______, K551_WIN_LOCK, _______,                     _______,                            _______, _______, _______, _______, RM_HUED, RM_VALD, RM_HUEU, _______, _______
    )
};

static bool win_locked;

#if defined(RGB_MATRIX_ENABLE)
/* Use enabled QMK animations directly, not obsolete RGB_M_* keycodes.
 * If the keyboard is built without reactive tracking, Home/PgUp
 * fall back to non-reactive animations rather than failing to link.
 */
static const uint8_t effect_groups[6][3] = {
    {RGB_MATRIX_SOLID_COLOR, RGB_MATRIX_BREATHING, RGB_MATRIX_CYCLE_ALL},
#ifdef RGB_MATRIX_KEYREACTIVE_ENABLED
    {RGB_MATRIX_SOLID_REACTIVE_SIMPLE, RGB_MATRIX_SOLID_REACTIVE_WIDE, RGB_MATRIX_SOLID_REACTIVE_CROSS},
    {RGB_MATRIX_SPLASH, RGB_MATRIX_MULTISPLASH, RGB_MATRIX_SOLID_SPLASH},
#else
    {RGB_MATRIX_HUE_WAVE, RGB_MATRIX_HUE_PENDULUM, RGB_MATRIX_BAND_VAL},
    {RGB_MATRIX_CYCLE_OUT_IN_DUAL, RGB_MATRIX_FLOWER_BLOOMING, RGB_MATRIX_BAND_SPIRAL_VAL},
#endif
    {RGB_MATRIX_CYCLE_LEFT_RIGHT, RGB_MATRIX_CYCLE_UP_DOWN, RGB_MATRIX_RAINBOW_MOVING_CHEVRON},
    {RGB_MATRIX_CYCLE_PINWHEEL, RGB_MATRIX_CYCLE_SPIRAL, RGB_MATRIX_CYCLE_OUT_IN},
    {RGB_MATRIX_RAINDROPS, RGB_MATRIX_PIXEL_RAIN, RGB_MATRIX_STARLIGHT},
};

static void k551_select_group(uint8_t group) {
    const uint8_t *modes = effect_groups[group];
    const uint8_t current = rgb_matrix_get_mode();
    uint8_t next = modes[0];

    if (rgb_matrix_is_enabled()) {
        if (current == modes[0]) {
            next = modes[1];
        } else if (current == modes[1]) {
            next = modes[2];
        }
    }

    rgb_matrix_enable_noeeprom();
    rgb_matrix_mode_noeeprom(next);
}

/* All native effects remain available; never enter the host-only effect. */
static void k551_step_native(bool forward) {
    uint8_t mode = rgb_matrix_get_mode();

    do {
        if (forward) {
            mode = (mode >= RGB_MATRIX_EFFECT_MAX - 1) ? 1 : mode + 1;
        } else {
            mode = (mode <= 1 || mode >= RGB_MATRIX_EFFECT_MAX) ? RGB_MATRIX_EFFECT_MAX - 1 : mode - 1;
        }
#if defined(SIGNALRGB_SUPPORT_ENABLE)
    } while (mode == RGB_MATRIX_SIGNALRGB);
#else
    } while (false);
#endif

    rgb_matrix_enable_noeeprom();
    rgb_matrix_mode_noeeprom(mode);
}

/* Reset lighting only; do not erase keyboard EEPROM or keymaps. */
static void k551_reset_lighting(void) {
    rgb_matrix_enable_noeeprom();
    rgb_matrix_sethsv_noeeprom(0, 255, 255);
    rgb_matrix_set_speed_noeeprom(128);
    rgb_matrix_set_flags_noeeprom(LED_FLAG_ALL);
    rgb_matrix_mode_noeeprom(RGB_MATRIX_CYCLE_LEFT_RIGHT);
}

/* Apply native adjustments immediately; housekeeping persists them later. */
static bool k551_process_rgb_adjustment(uint16_t keycode, keyrecord_t *record) {
#ifdef RGB_TRIGGER_ON_KEYDOWN
    if (record->event.pressed) {
#else
    if (!record->event.pressed) {
#endif
        bool shifted = get_mods() & MOD_MASK_SHIFT;
        switch (keycode) {
            case QK_RGB_MATRIX_HUE_UP:
                if (shifted) {
                    rgb_matrix_decrease_hue_noeeprom();
                } else {
                    rgb_matrix_increase_hue_noeeprom();
                }
                return false;
            case QK_RGB_MATRIX_HUE_DOWN:
                if (shifted) {
                    rgb_matrix_increase_hue_noeeprom();
                } else {
                    rgb_matrix_decrease_hue_noeeprom();
                }
                return false;
            case QK_RGB_MATRIX_SATURATION_UP:
                if (shifted) {
                    rgb_matrix_decrease_sat_noeeprom();
                } else {
                    rgb_matrix_increase_sat_noeeprom();
                }
                return false;
            case QK_RGB_MATRIX_SATURATION_DOWN:
                if (shifted) {
                    rgb_matrix_increase_sat_noeeprom();
                } else {
                    rgb_matrix_decrease_sat_noeeprom();
                }
                return false;
            case QK_RGB_MATRIX_VALUE_UP:
                if (shifted) {
                    rgb_matrix_decrease_val_noeeprom();
                } else {
                    rgb_matrix_increase_val_noeeprom();
                }
                return false;
            case QK_RGB_MATRIX_VALUE_DOWN:
                if (shifted) {
                    rgb_matrix_increase_val_noeeprom();
                } else {
                    rgb_matrix_decrease_val_noeeprom();
                }
                return false;
            case QK_RGB_MATRIX_SPEED_UP:
                if (shifted) {
                    rgb_matrix_decrease_speed_noeeprom();
                } else {
                    rgb_matrix_increase_speed_noeeprom();
                }
                return false;
            case QK_RGB_MATRIX_SPEED_DOWN:
                if (shifted) {
                    rgb_matrix_increase_speed_noeeprom();
                } else {
                    rgb_matrix_decrease_speed_noeeprom();
                }
                return false;
        }
    }

    return true;
}
#endif

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    /* Preserve Fn+F12: tap toggles native RGB, hold/release changes owner. */
#if defined(SIGNALRGB_SUPPORT_ENABLE) && defined(RGB_MATRIX_ENABLE)
    if (keycode == RM_TOGG) {
        if (record->event.pressed) {
            srgb_hold_pressed = true;
            srgb_hold_timer = timer_read();
        } else if (srgb_hold_pressed) {
            srgb_hold_pressed = false;
            if (timer_elapsed(srgb_hold_timer) >= 1500) {
                signalrgb_toggle_hardware_override();
            } else if (!signalrgb_host_active()) {
                rgb_matrix_toggle_noeeprom();
            }
        }
        return false;
    }
#endif

    /* Windows/Menu gaming lock is independent of lighting ownership. */
    if (keycode == K551_WIN_LOCK) {
        if (record->event.pressed) {
            win_locked = !win_locked;
            if (win_locked) {
                unregister_code(KC_LGUI);
                unregister_code(KC_RGUI);
                unregister_code(KC_APP);
            }
        }
        return false;
    }

    if (win_locked && (keycode == KC_LGUI || keycode == KC_RGUI || keycode == KC_APP)) {
        return false;
    }

#if defined(RGB_MATRIX_ENABLE)
    if (keycode >= K551_INS && keycode <= K551_RESET) {
#if defined(SIGNALRGB_SUPPORT_ENABLE)
        if (signalrgb_host_active()) {
            return false;
        }
#endif
        if (record->event.pressed) {
            if (keycode <= K551_PGDN) {
                k551_select_group(keycode - K551_INS);
            } else if (keycode == K551_RESET) {
                k551_reset_lighting();
            } else {
                k551_step_native(keycode == K551_NEXT);
            }
        }
        return false;
    }

#if defined(SIGNALRGB_SUPPORT_ENABLE)
    /* Block native lighting keys while SignalRGB owns the pixels. */
    if (signalrgb_host_active()) {
        switch (keycode) {
            case RM_NEXT:
            case RM_PREV:
            case RM_SPDU:
            case RM_SPDD:
            case RM_VALU:
            case RM_VALD:
            case RM_HUEU:
            case RM_HUED:
            case QK_RGB_MATRIX_SATURATION_UP:
            case QK_RGB_MATRIX_SATURATION_DOWN:
                return false;
        }
    }
#endif
    return k551_process_rgb_adjustment(keycode, record);
#endif

    return true;
}


#if defined(RGB_MATRIX_ENABLE)
#include "eeconfig.h"
#include "timer.h"
#define K551_AUTOSAVE_DELAY 1500
static rgb_config_t k551_rgb_snapshot;
static uint32_t k551_rgb_changed_at;
static bool k551_rgb_initialized;
static bool k551_rgb_dirty;
void housekeeping_task_user(void) {
    bool host_active = false;
#if defined(SIGNALRGB_SUPPORT_ENABLE)
    host_active = signalrgb_host_active();
#endif
    if (!host_active) {
        if (!k551_rgb_initialized) {
            k551_rgb_snapshot = rgb_matrix_config;
            k551_rgb_initialized = true;
        } else if (k551_rgb_snapshot.raw != rgb_matrix_config.raw) {
            k551_rgb_snapshot = rgb_matrix_config;
            k551_rgb_changed_at = timer_read32();
            k551_rgb_dirty = true;
        }
    }
    if (k551_rgb_dirty && timer_elapsed32(k551_rgb_changed_at) >= K551_AUTOSAVE_DELAY) {
        eeconfig_update_rgb_matrix(&k551_rgb_snapshot);
        k551_rgb_dirty = false;
    }
}
#endif
