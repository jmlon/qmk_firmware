// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Waking from WFI crashes this board: the first flash fetch came back with a
// flipped bit (seen in the TIM2 vector). Keep the CPU busy instead, and do not
// use WFI anywhere else either (see g413_carbon_eeprom.c).
#define CORTEX_ENABLE_WFI_IDLE FALSE

// Half of the 2 KB data EEPROM (g413_carbon_eeprom.c).
#define EEPROM_SIZE 1024

// "G" LED, active high.
#define GAME_MODE_LED_PIN B1

// Backlight on B7 = TIM4 channel 2 (AF2), active high, about 2 kHz.
#define BACKLIGHT_PWM_DRIVER PWMD4
#define BACKLIGHT_PWM_CHANNEL 2
#define BACKLIGHT_PAL_MODE 2
#define BACKLIGHT_PWM_COUNTER_FREQUENCY 2000000
#define BACKLIGHT_PWM_PERIOD 1024

// Romer-G switches can chatter as they wear, which shows up as doubled letters.
// Filter each key separately, and for longer than QMK's default of 5 ms.
#define DEBOUNCE 10
