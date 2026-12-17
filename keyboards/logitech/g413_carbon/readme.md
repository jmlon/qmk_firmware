# Logitech G413 Carbon (QMK port)

**Installing this on a stock keyboard? Follow [install.md](install.md).** It erases
the Logitech firmware permanently. To change keys or debug with `qmk console`, see
[customize.md](customize.md). This page is the technical summary.

Questions and problems: please open an
[issue](https://github.com/jmlon/qmk_firmware/issues) on GitHub.

* MCU: STM32L100RB-A (Cat.2, DEV_ID 0x429, LQFP64), flash-size register 64 KB
* Clock: 16 MHz crystal x6 = 96 MHz PLL VCO (USB 48 MHz) /3 = 32 MHz SYSCLK
* Matrix: 7 x 22, COL2ROW, see `matrix-map.md`
* LEDs (all active high): Caps Lock B2, game mode "G" B1, backlight B7 (TIM4 CH2 PWM)

## Building and flashing

    make logitech/g413_carbon:default:flash

then enter the bootloader in either way:

* **Fn + Esc** while the keyboard is running
* **Hold Esc while plugging in**: checked by the bootloader itself, so it works
  even when the installed firmware is broken

The bootloader restarts the keyboard when flashing finishes. To leave it without
flashing, replug the keyboard.

## Bootloader

The chip's ROM bootloader is USART-only, so `bootloader/` holds a small USB DFU
(DfuSe) one for the first 8 KB of flash; QMK is linked at 0x08002000. It uses
ST's DFU USB IDs (0483:df11) so that dfu-util and QMK tools recognise it.

It is installed once over SWD, with the keyboard's USB unplugged if the ST-Link
supplies 3.3 V:

    make -C keyboards/logitech/g413_carbon/bootloader flash-swd

## ChibiOS patch

ChibiOS assumes a GPIO port E that this chip lacks. After a submodule update:

    git -C lib/chibios apply ../../keyboards/logitech/g413_carbon/chibios-stm32l100-no-gpioe.patch

The stock firmware was read-protected; unlocking the chip erased it for good.
