// SPDX-License-Identifier: GPL-2.0-or-later
//
// USB DFU (DfuSe) bootloader for the Logitech G413 Carbon, STM32L100RB-A.
//
// The chip's ROM bootloader is USART-only, so this lives in the first 8 KB of
// flash and the application starts at 0x08002000. It stays in DFU mode when:
//   * the application left QMK's bootloader marker in RAM (QK_BOOT), or
//   * Esc is held at reset/power-up, which works with any broken application, or
//   * there is no plausible application vector table.
//
// Everything is polled, with no interrupts and no WFI (waking from WFI was seen
// to corrupt flash fetches on this board). SYSCLK is the 16 MHz crystal with
// zero flash wait states; the PLL only feeds USB.

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "stm32l1xx.h"

#define APP_BASE 0x08002000u
#define FLASH_LIMIT 0x08010000u
#define PAGE_SIZE_B 256u
#define HALF_PAGE 128u
#define XFER_SIZE 1024u

// Must match QMK's platforms/chibios/bootloaders/stm32_dfu.c: the last word of
// the application's 16 KB RAM region.
#define MARKER (*(volatile uint32_t *)0x20003FFCu)
#define MARKER_MAGIC 0xDEADBEEFu

// ---- Flash -----------------------------------------------------------------

static void flash_unlock(void) {
    while (FLASH->SR & FLASH_SR_BSY) {
    }
    if (FLASH->PECR & FLASH_PECR_PELOCK) {
        FLASH->PEKEYR = 0x89ABCDEFu;
        FLASH->PEKEYR = 0x02030405u;
    }
    if (FLASH->PECR & FLASH_PECR_PRGLOCK) {
        FLASH->PRGKEYR = 0x8C9DAEBFu;
        FLASH->PRGKEYR = 0x13141516u;
    }
    FLASH->SR = FLASH_SR_EOP | FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_SIZERR | FLASH_SR_OPTVERR | FLASH_SR_RDERR;
}

static void flash_lock(void) {
    FLASH->PECR |= FLASH_PECR_PRGLOCK;
    FLASH->PECR |= FLASH_PECR_PELOCK;
}

// Half-page programming must run from RAM (RM0038): flash is busy meanwhile.
__attribute__((section(".ramfunc"), noinline, long_call)) static void write_half_page(volatile uint32_t *dst, const uint32_t *src) {
    FLASH->PECR |= FLASH_PECR_FPRG;
    FLASH->PECR |= FLASH_PECR_PROG;
    for (uint32_t i = 0; i < HALF_PAGE / 4; i++) {
        dst[i] = src[i];
    }
    while (FLASH->SR & FLASH_SR_BSY) {
    }
    FLASH->PECR &= ~(FLASH_PECR_FPRG | FLASH_PECR_PROG);
}

static bool in_app(uint32_t addr, uint32_t len) {
    return addr >= APP_BASE && addr < FLASH_LIMIT && len <= FLASH_LIMIT - addr;
}

__attribute__((used, noinline)) bool flash_erase_page(uint32_t addr) {
    if (!in_app(addr, PAGE_SIZE_B) || (addr % PAGE_SIZE_B)) {
        return false;
    }
    flash_unlock();
    FLASH->PECR |= FLASH_PECR_ERASE;
    FLASH->PECR |= FLASH_PECR_PROG;
    *(volatile uint32_t *)addr = 0;
    while (FLASH->SR & FLASH_SR_BSY) {
    }
    FLASH->PECR &= ~(FLASH_PECR_ERASE | FLASH_PECR_PROG);
    flash_lock();
    // Erased flash reads as zero on the STM32L1.
    for (uint32_t i = 0; i < PAGE_SIZE_B; i += 4) {
        if (*(volatile uint32_t *)(addr + i) != 0) {
            return false;
        }
    }
    return true;
}

// buf must be word-aligned and have room to pad len up to a half page.
__attribute__((used, noinline)) bool flash_write(uint32_t addr, uint8_t *buf, uint32_t len) {
    uint32_t padded = (len + HALF_PAGE - 1) & ~(HALF_PAGE - 1);
    if (len == 0 || (addr % HALF_PAGE) || !in_app(addr, padded)) {
        return false;
    }
    memset(buf + len, 0, padded - len);
    flash_unlock();
    for (uint32_t i = 0; i < padded; i += HALF_PAGE) {
        write_half_page((volatile uint32_t *)(addr + i), (const uint32_t *)(buf + i));
    }
    flash_lock();
    return memcmp((const void *)addr, buf, padded) == 0;
}

// ---- USB descriptors -------------------------------------------------------

// ST's DFU IDs, because the device speaks ST's DfuSe protocol and host tools
// (dfu-util defaults in QMK, QMK Toolbox, udev rules) look for exactly these.
static const uint8_t dev_desc[18] = {18, 1, 0x00, 0x02, 0, 0, 0, 64, 0x83, 0x04, 0x11, 0xDF, 0x00, 0x01, 1, 2, 0, 1};

static const uint8_t cfg_desc[27] = {
    9, 2, 27, 0, 1, 1, 0, 0x80, 50,                        // configuration, bus powered, 100 mA
    9, 4, 0, 0, 0, 0xFE, 0x01, 0x02, 3,                    // DFU-mode interface, layout string
    9, 0x21, 0x0B, 0xFF, 0x00, XFER_SIZE & 0xFF, XFER_SIZE >> 8, 0x1A, 0x01, // DfuSe 1.1a
};

static const char *const strings[] = {
    "Logitech G413 Carbon (QMK)",
    "G413 Carbon DFU bootloader",
    "@Internal Flash  /0x08002000/224*256Bg",
};

// ---- USB device, endpoint 0 only -------------------------------------------

#define EP0R (*(volatile uint16_t *)(USB_BASE))
#define PMA(off) (*(volatile uint16_t *)(USB_PMAADDR + 2u * (off))) // 16-bit words on a 32-bit stride
#define PMA_TX 0x40u
#define PMA_RX 0x80u

#define EP_KEEP (USB_EP0R_EA | USB_EP0R_EP_KIND | USB_EP0R_EP_TYPE)
#define EP_CTRS (USB_EP0R_CTR_RX | USB_EP0R_CTR_TX)
#define STAT_STALL 1u
#define STAT_NAK 2u
#define STAT_VALID 3u

typedef enum { EP_IDLE, EP_IN_DATA, EP_IN_STATUS, EP_OUT_DATA, EP_OUT_STATUS } ep_phase_t;
typedef enum { ACT_NONE, ACT_FLASH, ACT_LEAVE } action_t;

static ep_phase_t     phase;
static const uint8_t *tx_ptr;
static uint32_t       tx_left;
static bool           tx_zlp;
static uint32_t       rx_want, rx_got;
static uint8_t        new_addr;
static action_t       action; // runs once the current control transfer is done

static uint32_t xfer_buf[XFER_SIZE / 4];
static uint8_t  small[128]; // string descriptors and short replies

static struct {
    uint8_t  request_type, request;
    uint16_t value, index, length;
} setup;

static void ep_stat_tx(uint16_t s) {
    uint16_t r = EP0R;
    EP0R       = (r & EP_KEEP) | EP_CTRS | ((r ^ (s << USB_EP0R_STAT_TX_Pos)) & USB_EP0R_STAT_TX);
}

static void ep_stat_rx(uint16_t s) {
    uint16_t r = EP0R;
    EP0R       = (r & EP_KEEP) | EP_CTRS | ((r ^ (s << USB_EP0R_STAT_RX_Pos)) & USB_EP0R_STAT_RX);
}

static void tx_packet(void) {
    uint32_t n = tx_left > 64 ? 64 : tx_left;
    for (uint32_t i = 0; i < n; i += 2) {
        PMA(PMA_TX + i) = tx_ptr[i] | ((i + 1 < n) ? tx_ptr[i + 1] << 8 : 0);
    }
    PMA(2) = n;
    tx_ptr += n;
    tx_left -= n;
    ep_stat_tx(STAT_VALID);
}

static void reply(const void *data, uint32_t len) {
    if (len > setup.length) {
        len = setup.length;
    }
    tx_ptr  = data;
    tx_left = len;
    tx_zlp  = len < setup.length && (len % 64) == 0 && len != 0;
    phase   = EP_IN_DATA;
    tx_packet();
}

static void ack(void) {
    tx_left = 0;
    phase   = EP_OUT_STATUS;
    tx_packet();
}

static void stall(void) {
    phase = EP_IDLE;
    ep_stat_tx(STAT_STALL);
    ep_stat_rx(STAT_STALL); // SETUP packets are still accepted
}

// ---- DFU / DfuSe -----------------------------------------------------------

enum { DFU_DNLOAD = 1, DFU_UPLOAD, DFU_GETSTATUS, DFU_CLRSTATUS, DFU_GETSTATE, DFU_ABORT };
enum { ST_IDLE = 2, ST_DNLOAD_SYNC, ST_DNBUSY, ST_DNLOAD_IDLE, ST_MANIFEST_SYNC, ST_MANIFEST, ST_MANIFEST_WAIT, ST_UPLOAD_IDLE, ST_ERROR };
enum { OK = 0, ERR_TARGET = 1, ERR_ADDRESS = 8, ERR_STALLED = 15 };

static uint8_t  dfu_state = ST_IDLE, dfu_status = OK;
static uint32_t dfu_addr = APP_BASE;
static uint16_t blk_num, blk_len;

static void dfu_fail(uint8_t status) {
    dfu_state  = ST_ERROR;
    dfu_status = status;
}

// A complete DNLOAD block is in xfer_buf: run it.
static void dfu_do_block(void) {
    const uint8_t *b = (const uint8_t *)xfer_buf;
    dfu_state        = ST_DNLOAD_IDLE;
    if (blk_num == 0) {
        uint32_t addr = b[1] | (b[2] << 8) | (b[3] << 16) | ((uint32_t)b[4] << 24);
        if (blk_len == 5 && b[0] == 0x21) {
            dfu_addr = addr;
        } else if (blk_len == 5 && b[0] == 0x41) {
            if (!in_app(addr, 1)) {
                dfu_fail(ERR_ADDRESS);
            } else if (!flash_erase_page(addr & ~(PAGE_SIZE_B - 1))) {
                dfu_fail(ERR_TARGET);
            }
        } else {
            dfu_fail(ERR_TARGET); // mass erase, read unprotect: not supported
        }
    } else if (blk_num >= 2) {
        uint32_t addr = dfu_addr + (blk_num - 2u) * XFER_SIZE;
        if (!in_app(addr, blk_len)) {
            dfu_fail(ERR_ADDRESS);
        } else if (!flash_write(addr, (uint8_t *)xfer_buf, blk_len)) {
            dfu_fail(ERR_TARGET);
        }
    } else {
        dfu_fail(ERR_STALLED);
    }
}

static void dfu_request(void) {
    switch (setup.request) {
        case DFU_DNLOAD:
            if ((dfu_state != ST_IDLE && dfu_state != ST_DNLOAD_IDLE) || setup.length > XFER_SIZE) {
                dfu_fail(ERR_STALLED);
                stall();
            } else if (setup.length == 0) {
                dfu_state = ST_MANIFEST_SYNC;
                ack();
            } else {
                blk_num = setup.value;
                blk_len = setup.length;
                rx_want = setup.length;
                rx_got  = 0;
                phase   = EP_OUT_DATA;
            }
            return;
        case DFU_UPLOAD: {
            if (dfu_state != ST_IDLE && dfu_state != ST_UPLOAD_IDLE) {
                break;
            }
            if (setup.value == 0) {
                static const uint8_t cmds[] = {0x00, 0x21, 0x41};
                dfu_state                   = ST_UPLOAD_IDLE;
                reply(cmds, sizeof(cmds));
                return;
            }
            uint32_t addr = dfu_addr + (setup.value - 2u) * XFER_SIZE;
            if (setup.value < 2 || setup.length > XFER_SIZE || addr < FLASH_BASE || addr > FLASH_LIMIT) {
                break;
            }
            uint32_t n = FLASH_LIMIT - addr;
            dfu_state  = n < setup.length ? ST_IDLE : ST_UPLOAD_IDLE;
            if (n == 0) {
                tx_zlp  = false;
                tx_left = 0;
                phase   = EP_IN_DATA;
                tx_packet();
            } else {
                reply((const void *)addr, n);
            }
            return;
        }
        case DFU_GETSTATUS: {
            uint8_t poll_ms = 0;
            if (dfu_state == ST_DNLOAD_SYNC) {
                dfu_state = ST_DNBUSY;
                action    = ACT_FLASH;
                poll_ms   = blk_num == 0 ? 10 : 40;
            } else if (dfu_state == ST_MANIFEST_SYNC) {
                dfu_state = ST_MANIFEST;
                action    = ACT_LEAVE;
                poll_ms   = 50;
            }
            small[0] = dfu_status;
            small[1] = poll_ms;
            small[2] = small[3] = small[5] = 0;
            small[4]                       = dfu_state;
            reply(small, 6);
            return;
        }
        case DFU_CLRSTATUS:
        case DFU_ABORT:
            dfu_state  = ST_IDLE;
            dfu_status = OK;
            ack();
            return;
        case DFU_GETSTATE:
            small[0] = dfu_state;
            reply(small, 1);
            return;
    }
    dfu_fail(ERR_STALLED);
    stall();
}

// ---- Control transfers -----------------------------------------------------

static void std_request(void) {
    static uint8_t configured;
    switch (setup.request) {
        case 0: // GET_STATUS
            small[0] = small[1] = 0;
            reply(small, 2);
            return;
        case 1:  // CLEAR_FEATURE
        case 3:  // SET_FEATURE
        case 11: // SET_INTERFACE
            ack();
            return;
        case 5: // SET_ADDRESS, applied after the status stage
            new_addr = setup.value & 0x7F;
            ack();
            return;
        case 6: { // GET_DESCRIPTOR
            uint8_t type = setup.value >> 8, idx = setup.value & 0xFF;
            if (type == 1) {
                reply(dev_desc, sizeof(dev_desc));
            } else if (type == 2 && idx == 0) {
                reply(cfg_desc, sizeof(cfg_desc));
            } else if (type == 3 && idx == 0) {
                static const uint8_t lang[] = {4, 3, 0x09, 0x04};
                reply(lang, sizeof(lang));
            } else if (type == 3 && idx <= sizeof(strings) / sizeof(strings[0])) {
                const char *s = strings[idx - 1];
                uint32_t    n = 2;
                while (*s && n < sizeof(small)) {
                    small[n++] = *s++;
                    small[n++] = 0;
                }
                small[0] = n;
                small[1] = 3;
                reply(small, n);
            } else {
                break;
            }
            return;
        }
        case 8: // GET_CONFIGURATION
            small[0] = configured;
            reply(small, 1);
            return;
        case 9: // SET_CONFIGURATION
            configured = setup.value;
            ack();
            return;
        case 10: // GET_INTERFACE
            small[0] = 0;
            reply(small, 1);
            return;
    }
    stall();
}

static void leave(void) {
    for (volatile uint32_t i = 0; i < 40000; i++) { // let the last packet finish
    }
    SYSCFG->PMC &= ~SYSCFG_PMC_USB_PU;
    for (volatile uint32_t i = 0; i < 200000; i++) { // make the host see the unplug
    }
    NVIC_SystemReset();
}

static void transfer_done(void) {
    action_t a = action;
    phase      = EP_IDLE;
    action     = ACT_NONE;
    if (a == ACT_FLASH) {
        dfu_do_block();
    } else if (a == ACT_LEAVE) {
        leave();
    }
}

static void on_tx(void) {
    if (phase == EP_IN_DATA) {
        if (tx_left) {
            tx_packet();
        } else if (tx_zlp) {
            tx_zlp = false;
            tx_packet();
        } else {
            phase = EP_IN_STATUS;
        }
    } else if (phase == EP_OUT_STATUS) {
        if (new_addr) {
            USB->DADDR = USB_DADDR_EF | new_addr;
            new_addr   = 0;
        }
        transfer_done();
    }
}

static void on_rx(bool is_setup) {
    uint32_t n = PMA(6) & 0x3FF;
    uint8_t  pkt[64];
    if (n > sizeof(pkt)) {
        n = sizeof(pkt);
    }
    for (uint32_t i = 0; i < n; i += 2) {
        uint16_t w = PMA(PMA_RX + i);
        pkt[i]     = w;
        if (i + 1 < n) {
            pkt[i + 1] = w >> 8;
        }
    }

    if (is_setup) {
        // A new SETUP aborts whatever was in progress.
        phase    = EP_IDLE;
        action   = ACT_NONE;
        new_addr = 0;
        memcpy(&setup, pkt, sizeof(setup));
        ep_stat_rx(STAT_VALID); // data OUT or status OUT stage
        uint8_t kind = setup.request_type & 0x60;
        if (n != 8) {
            stall();
        } else if (kind == 0x00) {
            std_request();
        } else if (kind == 0x20) {
            dfu_request();
        } else {
            stall();
        }
        return;
    }

    if (phase == EP_OUT_DATA) {
        if (n > rx_want - rx_got) {
            n = rx_want - rx_got;
        }
        memcpy((uint8_t *)xfer_buf + rx_got, pkt, n);
        rx_got += n;
        if (rx_got == rx_want) {
            dfu_state = ST_DNLOAD_SYNC;
            ack();
        }
        ep_stat_rx(STAT_VALID);
    } else {
        ep_stat_rx(STAT_VALID);
        if (phase == EP_IN_DATA || phase == EP_IN_STATUS) {
            transfer_done(); // status OUT stage (or the host ended the read early)
        }
    }
}

static void usb_bus_reset(void) {
    phase    = EP_IDLE;
    action   = ACT_NONE;
    new_addr = 0;
    // EP0R itself has been cleared by the bus reset.
    USB->BTABLE = 0;
    PMA(0)      = PMA_TX;
    PMA(2)      = 0;
    PMA(4)      = PMA_RX;
    PMA(6)      = 0x8400; // one 64-byte receive buffer
    EP0R        = USB_EP0R_EP_TYPE_0 | EP_CTRS;
    ep_stat_tx(STAT_NAK);
    ep_stat_rx(STAT_VALID);
    USB->DADDR = USB_DADDR_EF;
}

static void dfu_main(void) {
    // Voltage range 1: needed for the 96 MHz PLL VCO.
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    while (PWR->CSR & PWR_CSR_VOSF) {
    }
    PWR->CR = (PWR->CR & ~PWR_CR_VOS) | PWR_CR_VOS_0;
    while (PWR->CSR & PWR_CSR_VOSF) {
    }
    // SYSCLK = HSE 16 MHz; PLL = HSE x6 = 96 MHz VCO, /2 = 48 MHz for USB.
    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY)) {
    }
    RCC->CFGR = RCC_CFGR_PLLSRC_HSE | RCC_CFGR_PLLMUL6 | RCC_CFGR_PLLDIV3;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) {
    }
    RCC->CFGR |= RCC_CFGR_SW_HSE;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSE) {
    }

    // PA11/PA12 stay in their reset state (inputs): the transceiver takes over.
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    RCC->APB1ENR |= RCC_APB1ENR_USBEN;
    (void)RCC->APB1ENR;
    // Coming from the application the host must first notice the disconnect.
    for (volatile uint32_t i = 0; i < 200000; i++) {
    }
    USB->CNTR = USB_CNTR_FRES; // leave power-down
    for (volatile uint32_t i = 0; i < 100; i++) {
    }
    USB->CNTR = 0;
    USB->ISTR = 0;
    SYSCFG->PMC |= SYSCFG_PMC_USB_PU;

    while (true) {
        uint16_t istr = USB->ISTR;
        if (istr & USB_ISTR_RESET) {
            USB->ISTR = (uint16_t)~USB_ISTR_RESET;
            usb_bus_reset();
            continue;
        }
        if (istr & USB_ISTR_CTR) {
            uint16_t ep = EP0R;
            // If both are pending, the IN completion is always the older one.
            if (ep & USB_EP0R_CTR_TX) {
                EP0R = (ep & EP_KEEP) | USB_EP0R_CTR_RX;
                on_tx();
            } else if (ep & USB_EP0R_CTR_RX) {
                EP0R = (ep & EP_KEEP) | USB_EP0R_CTR_TX;
                on_rx(ep & USB_EP0R_SETUP);
            }
        }
    }
}

// ---- Boot decision ---------------------------------------------------------

// Esc sits at row C4 / column C12: pull the row low, read the column.
static bool esc_held(void) {
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;
    (void)RCC->AHBENR;
    GPIOC->OTYPER |= 1u << 4;
    GPIOC->BSRR  = 1u << (4 + 16);
    GPIOC->PUPDR = 1u << (12 * 2);
    GPIOC->MODER = 1u << (4 * 2);
    bool held    = true;
    for (uint32_t k = 0; k < 8; k++) {
        for (volatile uint32_t i = 0; i < 200; i++) {
        }
        if (GPIOC->IDR & (1u << 12)) {
            held = false;
        }
    }
    RCC->AHBRSTR |= RCC_AHBRSTR_GPIOCRST;
    RCC->AHBRSTR &= ~RCC_AHBRSTR_GPIOCRST;
    RCC->AHBENR &= ~RCC_AHBENR_GPIOCEN;
    return held;
}

static bool app_valid(void) {
    uint32_t sp = *(volatile uint32_t *)APP_BASE, pc = *(volatile uint32_t *)(APP_BASE + 4);
    return sp > 0x20000000u && sp <= 0x20008000u && (sp & 3u) == 0 && (pc & 1u) && in_app(pc & ~1u, 2);
}

__attribute__((naked, noreturn)) static void jump(__attribute__((unused)) uint32_t sp, __attribute__((unused)) uint32_t pc) {
    __asm volatile("msr msp, r0\n bx r1\n");
}

int main(void) {
    bool requested = MARKER == MARKER_MAGIC;
    MARKER         = 0;
    if (!requested && app_valid() && !esc_held()) {
        SCB->VTOR = APP_BASE;
        __DSB();
        jump(*(volatile uint32_t *)APP_BASE, *(volatile uint32_t *)(APP_BASE + 4));
    }
    dfu_main();
}

// ---- Startup ---------------------------------------------------------------

extern uint32_t _sdata[], _edata[], _sidata[], _sbss[], _ebss[], _estack[];

__attribute__((noreturn)) void Reset_Handler(void) {
    for (uint32_t *d = _sdata, *s = _sidata; d < _edata;) {
        *d++ = *s++;
    }
    for (uint32_t *d = _sbss; d < _ebss;) {
        *d++ = 0;
    }
    main();
    __builtin_unreachable();
}

static void fault(void) {
    while (true) {
    }
}

__attribute__((section(".vectors"), used)) static const void *const vectors[16] = {
    _estack, Reset_Handler, fault, fault, fault, fault, fault, 0, 0, 0, 0, fault, fault, 0, fault, fault,
};
