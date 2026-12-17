// SPDX-License-Identifier: GPL-2.0-or-later
//
// LED discovery for the G413 Carbon: exercises the 16 GPIOs the key matrix does not
// use, one at a time, controlled from the keyboard itself. Watch the LEDs and
// "qmk console". No key types anything in this keymap.
//
//   Right / Left  next / previous pin (the old one is released)
//   W             blink weakly, with the internal pull-up/pull-down (default)
//   S             blink strongly, as a push-pull output
//   Up / Down     hold strongly high / low
//   Space         release the pin
//   Esc           bootloader, to flash the next firmware

// Same layout as the default keymap: keys are recognised by their keycode.
#include "../default/keymap.c"
#include "print.h"
#include "hal.h"

typedef struct {
    stm32_gpio_t *port;
    uint8_t       pad;
    const char   *name;
} pin_def_t;

static const pin_def_t pins[] = {
    {GPIOB, 0, "B0"},   {GPIOB, 1, "B1"},   {GPIOB, 2, "B2"},   {GPIOB, 6, "B6"},   {GPIOB, 7, "B7"},   {GPIOB, 8, "B8"},   {GPIOB, 9, "B9"},   {GPIOB, 10, "B10"},
    {GPIOB, 11, "B11"}, {GPIOB, 12, "B12"}, {GPIOB, 13, "B13"}, {GPIOB, 14, "B14"}, {GPIOB, 15, "B15"}, {GPIOC, 13, "C13"}, {GPIOC, 14, "C14"}, {GPIOC, 15, "C15"},
};
#define NPINS (sizeof(pins) / sizeof(pins[0]))
#define BLINK_MS 400

typedef enum { RELEASED, BLINK_WEAK, BLINK_STRONG, HOLD_HIGH, HOLD_LOW } drive_t;
static const char *const drive_name[] = {"released", "blink weak", "blink STRONG", "hold HIGH", "hold LOW"};

static uint8_t  cur   = 0;
static drive_t  drive = RELEASED;
static bool     level;
static uint32_t last_toggle;

static void release_pin(void) {
    palSetPadMode(pins[cur].port, pins[cur].pad, PAL_MODE_INPUT);
}

static void set_weak(bool high) {
    palSetPadMode(pins[cur].port, pins[cur].pad, high ? PAL_MODE_INPUT_PULLUP : PAL_MODE_INPUT_PULLDOWN);
}

static void set_strong(bool high) {
    palWritePad(pins[cur].port, pins[cur].pad, high);
    palSetPadMode(pins[cur].port, pins[cur].pad, PAL_MODE_OUTPUT_PUSHPULL);
}

// Drive the pin for a few microseconds and check that it follows. If it does
// not, it is tied to a supply rail and must not be driven that way.
static bool can_drive(bool high) {
    chSysLock();
    set_strong(high);
    for (volatile uint8_t i = 0; i < 10; i++) {
    }
    bool follows = palReadPad(pins[cur].port, pins[cur].pad) == (high ? PAL_HIGH : PAL_LOW);
    release_pin();
    chSysUnlock();
    return follows;
}

static void start(drive_t d) {
    release_pin();
    drive = RELEASED;
    if ((d == BLINK_STRONG || d == HOLD_HIGH) && !can_drive(true)) {
        uprintf("%s: REFUSED, pin is tied low\n", pins[cur].name);
        return;
    }
    if ((d == BLINK_STRONG || d == HOLD_LOW) && !can_drive(false)) {
        uprintf("%s: REFUSED, pin is tied high\n", pins[cur].name);
        return;
    }
    drive       = d;
    level       = d != HOLD_LOW;
    last_toggle = timer_read32();
    if (d == BLINK_WEAK) {
        set_weak(level);
    } else if (d != RELEASED) {
        set_strong(level);
    }
    uprintf("%s (%u/%u): %s\n", pins[cur].name, cur + 1, (unsigned)NPINS, drive_name[d]);
}

// What the board does to the pin when nothing drives it.
static void print_idle(void) {
    set_weak(true);
    wait_us(50);
    bool up = palReadPad(pins[cur].port, pins[cur].pad);
    set_weak(false);
    wait_us(50);
    bool down = palReadPad(pins[cur].port, pins[cur].pad);
    release_pin();
    uprintf("---- %s: %s\n", pins[cur].name, up && !down ? "floating" : up ? "held high by the board" : "held low by the board");
}

static void select_pin(int8_t step) {
    release_pin();
    cur = (cur + NPINS + step) % NPINS;
    print_idle();
    start(BLINK_WEAK);
}

void housekeeping_task_user(void) {
    if ((drive == BLINK_WEAK || drive == BLINK_STRONG) && timer_elapsed32(last_toggle) >= BLINK_MS) {
        last_toggle = timer_read32();
        level       = !level;
        if (drive == BLINK_WEAK) {
            set_weak(level);
        } else {
            set_strong(level);
        }
    }
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (record->event.pressed) {
        switch (keycode) {
            case KC_RGHT: select_pin(1); break;
            case KC_LEFT: select_pin(-1); break;
            case KC_W: start(BLINK_WEAK); break;
            case KC_S: start(BLINK_STRONG); break;
            case KC_UP: start(HOLD_HIGH); break;
            case KC_DOWN: start(HOLD_LOW); break;
            case KC_SPC: start(RELEASED); break;
            case KC_ESC: reset_keyboard(); break;
        }
    }
    return false;
}
