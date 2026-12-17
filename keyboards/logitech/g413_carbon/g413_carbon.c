// SPDX-License-Identifier: GPL-2.0-or-later
#include "quantum.h"

// The "G" LED shows game mode: the Windows keys are disabled (GU_TOGG).
static bool suspended = false;

static void update_game_led(void) {
    static bool lit = false;
    bool        on  = keymap_config.no_gui && !suspended;
    if (on != lit) {
        lit = on;
        gpio_write_pin(GAME_MODE_LED_PIN, on);
    }
}

void keyboard_pre_init_kb(void) {
    gpio_write_pin_low(GAME_MODE_LED_PIN);
    gpio_set_pin_output(GAME_MODE_LED_PIN);
    keyboard_pre_init_user();
}

void housekeeping_task_kb(void) {
    update_game_led();
}

void suspend_power_down_kb(void) {
    suspended = true;
    update_game_led();
    suspend_power_down_user();
}

void suspend_wakeup_init_kb(void) {
    suspended = false;
    update_game_led();
    suspend_wakeup_init_user();
}
