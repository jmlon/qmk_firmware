# STM32L100RBT6-A is not in QMK's mcu_selection.mk, so the ChibiOS target is
# described here directly.
MCU_FAMILY = STM32
MCU_SERIES = STM32L1xx
ARMV = 7

# 64 KB flash (per the F_SIZE register), 8 KB of it bootloader / 16 KB RAM; see ld/
MCU_LDSCRIPT = STM32L100xBA_G413_CARBON
MCU_STARTUP = stm32l1xx

BOARD = LOGITECH_G413_CARBON

# QMK's L0/L1 EEPROM driver uses WFI, which crashes this board.
EEPROM_DRIVER = custom
SRC += g413_carbon_eeprom.c

# The ROM bootloader of this chip is USART-only, so bootloader/ provides a USB
# DFU one in the first 8 KB of flash. It uses the same protocol, USB IDs and RAM
# marker as ST's, hence BOOTLOADER = stm32-dfu with only the addresses changed.
STM32_BOOTLOADER_ADDRESS = 0x08000000
DFU_ARGS = -d 0483:DF11 -a 0 -s 0x08002000:leave

# Per-key debouncing, see DEBOUNCE in config.h.
DEBOUNCE_TYPE = sym_defer_pk
