// SPDX-License-Identifier: GPL-2.0-or-later
//
// Driver for the STM32L1 data EEPROM. QMK's own L0/L1 driver sleeps with WFI
// while a write completes, and waking from WFI crashes this board (see
// CORTEX_ENABLE_WFI_IDLE in config.h), so this one polls instead.
#include <string.h>
#include <hal.h>
#include "eeprom_driver.h"

#define EE_BASE 0x08080000u

static void write_word(uint32_t offset, uint32_t value) {
    volatile uint32_t *word = (volatile uint32_t *)(EE_BASE + offset);
    if (*word == value) {
        return;
    }
    while (FLASH->SR & FLASH_SR_BSY) {
    }
    if (FLASH->PECR & FLASH_PECR_PELOCK) {
        FLASH->PEKEYR = 0x89ABCDEFu;
        FLASH->PEKEYR = 0x02030405u;
    }
    *word = value;
    while (FLASH->SR & FLASH_SR_BSY) {
    }
    FLASH->PECR |= FLASH_PECR_PELOCK;
}

void eeprom_driver_init(void) {}

void eeprom_driver_format(bool erase) {
    if (erase) {
        eeprom_driver_erase();
    }
}

void eeprom_driver_erase(void) {
    for (uint32_t offset = 0; offset < EEPROM_SIZE; offset += 4) {
        write_word(offset, 0);
    }
}

void eeprom_read_block(void *buf, const void *addr, size_t len) {
    uint32_t offset = (uint32_t)addr;
    uint8_t *out    = buf;
    for (size_t i = 0; i < len; i++) {
        out[i] = (offset + i < EEPROM_SIZE) ? *(volatile uint8_t *)(EE_BASE + offset + i) : 0;
    }
}

void eeprom_write_block(const void *buf, void *addr, size_t len) {
    uint32_t       offset = (uint32_t)addr;
    const uint8_t *in     = buf;
    while (len && offset < EEPROM_SIZE) {
        // Merge the bytes that fall in this word, then write it once.
        uint32_t base  = offset & ~3u;
        uint32_t value = *(volatile uint32_t *)(EE_BASE + base);
        while (len && offset < base + 4) {
            ((uint8_t *)&value)[offset++ - base] = *in++;
            len--;
        }
        write_word(base, value);
    }
}
