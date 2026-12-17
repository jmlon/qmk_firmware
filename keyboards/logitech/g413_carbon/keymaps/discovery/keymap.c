// SPDX-License-Identifier: GPL-2.0-or-later
//
// Matrix discovery for the G413 Carbon: finds which MCU pin pairs each key connects.
//
// Every candidate pin idles as an input with pull-up. One pin at a time is
// pulled low (open-drain, so it can never drive high), and every other
// candidate is read: a pressed key, through its diode, makes one other pin
// read low. Pairs present with no key pressed are recorded as the baseline
// at power-up and ignored afterwards.
//
// Output:
//   * QMK console ("qmk console"): "DOWN B3>C5" means driving B3 low pulls
//     C5 low, i.e. the diode conducts from C5 to B3.
//   * Data EEPROM at 0x08080640: every distinct pair seen, read back over SWD
//     with g413_carbon-matrix.tcl.
//
// Press one key at a time: several keys together can create ghost pairs.

#include QMK_KEYBOARD_H
#include "print.h"
#include "hal.h"

// No keys: the matrix is a no-op while discovering.
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {{{KC_NO}}};

typedef struct {
    stm32_gpio_t *port;
    uint8_t       pad;
    char          name[4];
} cand_t;

#define PA(n) {GPIOA, n, "A" #n}
#define PB(n) {GPIOB, n, "B" #n}
#define PC(n) {GPIOC, n, "C" #n}

// All LQFP64 GPIOs except USB (PA11/12), SWD (PA13/14) and HSE (PH0/1).
// The index into this table is what the EEPROM log stores.
static const cand_t cand[] = {
    PA(0), PA(1), PA(2), PA(3), PA(4), PA(5), PA(6), PA(7), PA(8), PA(9), PA(10), PA(15),
    PB(0), PB(1), PB(2), PB(3), PB(4), PB(5), PB(6), PB(7), PB(8), PB(9), PB(10), PB(11), PB(12), PB(13), PB(14), PB(15),
    PC(0), PC(1), PC(2), PC(3), PC(4), PC(5), PC(6), PC(7), PC(8), PC(9), PC(10), PC(11), PC(12), PC(13), PC(14), PC(15),
    {GPIOD, 2, "D2"},
};
#define NCAND (sizeof(cand) / sizeof(cand[0]))
_Static_assert(NCAND <= 64, "candidate masks are 64-bit");

#define BIT(i) (1ull << (i))
#define SETTLE_US 15
#define DEBOUNCE_SCANS 4
#define BASELINE_SCANS 50

// ---- EEPROM pair log -------------------------------------------------------
#define LOG_BASE 0x08080640u
#define LOG_MAGIC 0x5852544Du // "MTRX"
#define LOG_PAIRS (LOG_BASE + 8u)
#define LOG_MAX ((0x08080800u - LOG_PAIRS) / 2u)

static void ee_unlock(void) {
    while (FLASH->SR & FLASH_SR_BSY) {
    }
    if (FLASH->PECR & FLASH_PECR_PELOCK) {
        FLASH->PEKEYR = 0x89ABCDEFu;
        FLASH->PEKEYR = 0x02030405u;
    }
}

static void ee_lock(void) {
    while (FLASH->SR & FLASH_SR_BSY) {
    }
    FLASH->PECR |= FLASH_PECR_PELOCK;
}

static void ee_write32(uint32_t addr, uint32_t v) {
    ee_unlock();
    *(volatile uint32_t *)addr = v;
    ee_lock();
}

static void ee_write16(uint32_t addr, uint16_t v) {
    ee_unlock();
    *(volatile uint16_t *)addr = v;
    ee_lock();
}

static uint64_t logged[NCAND]; // pairs already in the EEPROM log

static void log_init(void) {
    if (*(volatile uint32_t *)LOG_BASE != LOG_MAGIC) {
        ee_write32(LOG_BASE + 4u, 0);
        ee_write32(LOG_BASE, LOG_MAGIC);
    }
    uint32_t n = *(volatile uint32_t *)(LOG_BASE + 4u);
    for (uint32_t k = 0; k < n && k < LOG_MAX; k++) {
        uint16_t e = *(volatile uint16_t *)(LOG_PAIRS + 2u * k);
        uint8_t  d = e & 0xFF, s = e >> 8;
        if (d < NCAND && s < NCAND) {
            logged[d] |= BIT(s);
        }
    }
}

static void log_pair(uint8_t d, uint8_t s) {
    if (logged[d] & BIT(s)) {
        return;
    }
    uint32_t n = *(volatile uint32_t *)(LOG_BASE + 4u);
    if (n >= LOG_MAX) {
        return;
    }
    ee_write16(LOG_PAIRS + 2u * n, (uint16_t)(d | (s << 8)));
    ee_write32(LOG_BASE + 4u, n + 1u);
    logged[d] |= BIT(s);
}

// ---- Scanning --------------------------------------------------------------
static uint64_t read_low(void) {
    uint32_t a = GPIOA->IDR, b = GPIOB->IDR, c = GPIOC->IDR, d = GPIOD->IDR;
    uint64_t m = 0;
    for (uint8_t i = 0; i < NCAND; i++) {
        uint32_t idr = cand[i].port == GPIOA ? a : cand[i].port == GPIOB ? b : cand[i].port == GPIOC ? c : d;
        if (!(idr & (1u << cand[i].pad))) {
            m |= BIT(i);
        }
    }
    return m;
}

static uint64_t idle_low;           // pins already low with nothing driven
static uint64_t base[NCAND];        // pairs present with no key pressed
static uint64_t stable[NCAND];      // debounced pairs (baseline removed)
static uint64_t pending[NCAND];
static uint8_t  pending_cnt[NCAND];
static uint16_t scans;

static uint64_t drive_and_read(uint8_t i) {
    stm32_gpio_t *p = cand[i].port;
    uint8_t       n = cand[i].pad;
    palClearPad(p, n);
    palSetPadMode(p, n, PAL_MODE_OUTPUT_OPENDRAIN);
    wait_us(SETTLE_US);
    uint64_t low = read_low() & ~idle_low & ~BIT(i);
    palSetPadMode(p, n, PAL_MODE_INPUT_PULLUP);
    wait_us(SETTLE_US); // let the line recover before the next driver
    return low;
}

static void print_mask(const char *label, uint8_t d, uint64_t m) {
    for (uint8_t s = 0; s < NCAND; s++) {
        if (m & BIT(s)) {
            uprintf("%s %s>%s\n", label, cand[d].name, cand[s].name);
        }
    }
}

static void print_baseline(void) {
    uprintf("== G413 Carbon matrix discovery: %u candidate pins ==\n", (unsigned)NCAND);
    uprintf("idle-low pins:");
    for (uint8_t i = 0; i < NCAND; i++) {
        if (idle_low & BIT(i)) {
            uprintf(" %s", cand[i].name);
        }
    }
    uprintf("\n");
    for (uint8_t d = 0; d < NCAND; d++) {
        print_mask("BASE", d, base[d]);
    }
    uprintf("== press keys one at a time ==\n");
}

void keyboard_post_init_user(void) {
    debug_enable = true;
    for (uint8_t i = 0; i < NCAND; i++) {
        palSetPadMode(cand[i].port, cand[i].pad, PAL_MODE_INPUT_PULLUP);
    }
    wait_ms(5);
    idle_low = read_low();
    log_init();
}

void housekeeping_task_user(void) {
    if (scans < BASELINE_SCANS) {
        for (uint8_t d = 0; d < NCAND; d++) {
            base[d] |= drive_and_read(d);
        }
        if (++scans == BASELINE_SCANS) {
            print_baseline();
        }
        return;
    }

    // Repeat the baseline report every 30 s, for consoles attached late.
    static uint32_t last_report = 0;
    if (timer_elapsed32(last_report) > 30000) {
        last_report = timer_read32();
        print_baseline();
    }

    for (uint8_t d = 0; d < NCAND; d++) {
        uint64_t now = drive_and_read(d) & ~base[d];
        if (now != pending[d]) {
            pending[d]     = now;
            pending_cnt[d] = 0;
            continue;
        }
        if (pending_cnt[d] < DEBOUNCE_SCANS) {
            pending_cnt[d]++;
            continue;
        }
        if (now != stable[d]) {
            uint64_t down = now & ~stable[d], up = stable[d] & ~now;
            print_mask("DOWN", d, down);
            print_mask("UP  ", d, up);
            for (uint8_t s = 0; s < NCAND; s++) {
                if (down & BIT(s)) {
                    log_pair(d, s);
                }
            }
            stable[d] = now;
        }
    }
}
