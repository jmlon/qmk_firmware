# QMK on the Logitech G413 Carbon

How to replace the stock firmware of a Logitech G413 Carbon with
[QMK](https://docs.qmk.fm), and how to update it afterwards.

* **First installation** (once): needs the case open and an ST-Link programmer.
* **Later updates**: only the USB cable and one command. Go straight to
  [Updating the firmware](#updating-the-firmware).

> [!WARNING]
> **There is no way back to the Logitech firmware.** The chip is read-protected,
> so the stock firmware cannot be backed up, and removing the protection erases
> it permanently.

Tested on one keyboard: 104-key US (ANSI) layout, STM32L100RB-A chip. Other
layouts or board revisions may differ, so check the chip marking first.

## What you need

* An ST-Link programmer and a way to attach wires to the test pads on the board
* A second keyboard, as this one stops working until the installation is finished
* Linux (the commands below are for Debian/Ubuntu)

## 1. Prepare the computer

Install the compiler, the two flashing tools and the QMK command line:

```sh
sudo apt install git make pipx gcc-arm-none-eabi binutils-arm-none-eabi \
    libnewlib-arm-none-eabi openocd dfu-util
pipx install qmk
```

Get the source:

```sh
git clone -b logitech-g413-carbon https://github.com/jmlon/qmk_firmware.git qmk_firmware
cd qmk_firmware
git submodule update --init --recursive
```

Apply the ChibiOS patch. ChibiOS assumes a GPIO port that this chip does not
have, and the build fails without the patch. Repeat this after every submodule
update, because updating undoes it:

```sh
git -C lib/chibios apply ../../keyboards/logitech/g413_carbon/chibios-stm32l100-no-gpioe.patch
```

Allow your user to access the keyboard without `sudo`:

```sh
sudo tee /etc/udev/rules.d/60-g413-carbon-qmk.rules > /dev/null <<'RULES'
# Running firmware (for "qmk console")
KERNEL=="hidraw*", SUBSYSTEM=="hidraw", ATTRS{idVendor}=="feed", ATTRS{idProduct}=="0415", MODE="0660", TAG+="uaccess"
# Bootloader (for dfu-util)
SUBSYSTEM=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="df11", MODE="0660", TAG+="uaccess"
RULES
sudo udevadm control --reload-rules && sudo udevadm trigger
```

Check that everything builds before touching the keyboard:

```sh
make logitech/g413_carbon:default
```

All the remaining commands are run from the `qmk_firmware` folder.

## 2. Connect the ST-Link

> [!CAUTION]
> **Never connect the ST-Link's 3.3 V wire while the keyboard is plugged into
> USB.** The two power supplies can damage the programmer.

Unplug the keyboard's USB cable, then connect:

| ST-Link | Keyboard board | Wire in the photo |
|---|---|---|
| GND | pad with the yellow GND label in the photo | gray |
| 3.3 V | pad between GND and `CLK`, yellow 3.3V label in the photo | purple |
| SWCLK | pad marked `CLK` | blue |
| SWDIO | pad marked `DIO`, near the chip | green |

![ST-Link V2 wires soldered to the GND, 3.3 V, CLK and DIO pads, between the USB cable connector and the chip](LogitechG413-STLinkV2.jpg)

The yellow labels were added to the photo; they are not printed on the board. The pin
order differs between ST-Link models, so follow the names printed on yours, not the
wire positions in the photo. Make sure neighbouring pads do not touch each other.

Check the connection and the state of the read protection. This changes nothing:

```sh
openocd -f interface/stlink.cfg -f target/stm32l1.cfg \
  -c "init" -c "halt" \
  -c "echo OBR=[format 0x%08x [mrw 0x40023c1c]]" \
  -c "exit"
```

Look at the last two digits of `OBR`:

| Ends in | Meaning |
|---|---|
| `aa` | Not protected. Skip step 3. |
| `cc` | Permanently locked. This chip cannot be reprogrammed. |
| anything else, such as `0x00f800bb` | Protected, the normal state of a stock keyboard. Continue with step 3. |

## 3. Unlock the chip

**This erases the Logitech firmware for good:**

```sh
openocd -f interface/stlink.cfg -f target/stm32l1.cfg \
  -c "init" -c "halt" -c "stm32lx unlock 0" -c "exit"
```

It should print `STM32Lx unlocked, takes effect after power cycle`. Disconnect
the 3.3 V wire, reconnect it, and repeat the check from step 2: `OBR` should now
end in `aa`.

## 4. Install the bootloader

The bootloader is a small program that lets the keyboard be updated over USB. The
one built into the chip does not support USB, so this port includes its own:

```sh
make -C keyboards/logitech/g413_carbon/bootloader flash-swd
```

Now **disconnect the ST-Link**, then plug in the keyboard's USB cable. With no
firmware installed yet, the keyboard starts in the bootloader. Both commands
should find it:

```sh
lsusb | grep 0483:df11
dfu-util -l
```

## 5. Install QMK

```sh
make logitech/g413_carbon:default:flash
```

The keyboard restarts by itself and is ready to use. Once it works, you can close
the case: later updates do not need the ST-Link.

## Updating the firmware

1. Run the same command as in step 5. It builds the firmware, then waits for the
   bootloader:

   ```sh
   make logitech/g413_carbon:default:flash
   ```

2. Start the bootloader in either way:
   * Press **Fn + Esc**.
   * **Hold Esc while plugging in the keyboard.** This works even if the
     installed firmware is broken.

To leave the bootloader without flashing, unplug the keyboard and plug it back in.

To change what the keys do, or to debug with `qmk console`, see
[customize.md](customize.md).

To flash a `.bin` file that is already built, start the bootloader and run:

```sh
dfu-util -d 0483:df11 -a 0 -s 0x08002000:leave -D logitech_g413_carbon_default.bin
```

## Fn shortcuts

| Fn + | Action | Fn + | Action |
|---|---|---|---|
| Esc | start the bootloader | F10 | stop |
| F5 | backlight breathing on/off | F11 | previous track |
| F6 | backlight down | F12 | next track |
| F7 | backlight up | PrtSc | mute |
| F8 | game mode (disables the Windows keys) | ScrLk | volume down |
| F9 | play/pause | Pause | volume up |

## Troubleshooting

**The build fails with errors about `GPIOE`:** the ChibiOS patch is missing. Apply
it again (step 1).

**`dfu-util -l` finds nothing:** hold Esc before plugging in and keep it held for
a second. If `lsusb` shows `0483:df11` but `dfu-util` reports a permission error,
check the udev rule (step 1) and replug the keyboard.

**The keyboard connects but no key types:** one of the test firmwares (`leds` or
`discovery`) may be installed. Flash `default`.

**OpenOCD cannot find the chip:** check the GND, SWDIO and SWCLK wires, and that
the board has power.

## Recovery and reference

### Flash layout

| Address | Size | Contents |
|---|---|---|
| `0x08000000` | 8 KB | USB bootloader |
| `0x08002000` | 56 KB | QMK firmware |

### Flashing QMK with the ST-Link

Only needed if USB flashing is not possible. Connect the ST-Link as in step 2:

```sh
openocd -f interface/stlink.cfg -f target/stm32l1.cfg \
  -c "program logitech_g413_carbon_default.bin 0x08002000 verify reset exit"
```

The address must be `0x08002000`. Writing to `0x08000000` overwrites the
bootloader and the keyboard will not start; repeat steps 4 and 5 to repair it.

### Reading chip information

Flash size and chip type. This only works once the chip is unlocked:

```sh
openocd -f interface/stlink.cfg -f target/stm32l1.cfg \
  -c "init; halt; flash probe 0; flash info 0; exit"
```

Clock registers, useful when debugging the clock setup:

```sh
openocd -f interface/stlink.cfg -f target/stm32l1.cfg \
  -c "reset_config none" -c "init" \
  -c "echo RCC_CR=[format 0x%08x [mrw 0x40023800]]" \
  -c "echo RCC_CFGR=[format 0x%08x [mrw 0x40023808]]" \
  -c "exit"
```

### More details

* [readme.md](readme.md): hardware summary (clock, LEDs, bootloader)
* [matrix-map.md](matrix-map.md): which pins each key uses
* `keymaps/discovery` and `keymaps/leds`: test firmwares used to find the key and
  LED pins, useful for porting a similar keyboard
* `g413_carbon-matrix.tcl`: reads the `discovery` results over the ST-Link
