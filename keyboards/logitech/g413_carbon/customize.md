# Customizing and debugging

How to change what the G413 Carbon does, and how to see what it is doing with
`qmk console`. Install the firmware first ([install.md](install.md)). All commands
are run from the `qmk_firmware` folder.

## Command cheat sheet

| Command | What it does |
|---|---|
| `make logitech/g413_carbon:default` | Build only |
| `make logitech/g413_carbon:default:flash` | Build, wait for the bootloader, flash |
| `qmk new-keymap --skip-converter -kb logitech/g413_carbon -km mine` | Create your own keymap, `mine`, from the default one |
| `qmk console` | Show messages from the keyboard (Ctrl + C to stop) |
| `qmk console -l` | List keyboards that have a console |
| `qmk console -t` | Show messages with timestamps |
| `dfu-util -l` | Check whether the keyboard is in the bootloader |
| `qmk doctor` | Check the QMK setup on the computer |

The word after the first `:` is the keymap. These are included:

| Keymap | Purpose | Console |
|---|---|---|
| `default` | Normal use | no |
| `leds` | Finds LED pins; keys do not type | yes |
| `discovery` | Finds the pins of each key; keys do not type | yes |

## Make your own keymap

Work on a copy, so that `default` always remains as a known good firmware:

```sh
qmk new-keymap --skip-converter -kb logitech/g413_carbon -km mine
```

This creates `keyboards/logitech/g413_carbon/keymaps/mine/`. These files matter, and
you can create the last two if they do not exist:

| File | Contents |
|---|---|
| `keymap.c` | The keys of each layer, and your own code |
| `rules.mk` | Features to turn on or off |
| `config.h` | Settings for those features |

Build and flash it with `make logitech/g413_carbon:mine:flash`. If a change goes
wrong, hold Esc while plugging in the keyboard and flash `default`.

## Change keys

`keymap.c` has two layers: `_BASE`, and `_FN`, which is active while Fn is held.
Each entry is one key, in the same position as on the keyboard. `_______` means
"same as the layer below". Replace an entry to change the key:

| Entry | Effect |
|---|---|
| `KC_A`, `KC_F5`, `KC_HOME` | A normal key |
| `LCTL(KC_C)` | A shortcut, here Ctrl + C |
| `LCTL_T(KC_ESC)` | Ctrl when held, Esc when tapped; handy in place of `KC_CAPS` |
| `MO(_FN)` | Switch to the Fn layer while held |
| `TG(_FN)` | Turn the Fn layer on or off |
| `BL_UP`, `BL_DOWN`, `BL_TOGG` | Backlight up, down, on/off |
| `GU_TOGG` | Game mode: disable the Windows keys |
| `QK_BOOT` | Start the bootloader |
| `XXXXXXX` | Do nothing |

Keep `QK_BOOT` and `MO(_FN)` somewhere, or you will have to hold Esc at plug-in for
every update. The full list is in the
[QMK keycode reference](https://docs.qmk.fm/keycodes).

### Type text with one key

Define the key near the top of `keymap.c`, above `keymaps`, and put `MY_TEXT` in a
layer:

```c
enum my_keys { MY_TEXT = SAFE_RANGE };
```

Then add this at the end of the file:

```c
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (keycode == MY_TEXT && record->event.pressed) {
        SEND_STRING("Kind regards,\n");
        return false;
    }
    return true;
}
```

Do not store passwords this way: anyone with the keyboard can type them or read them
from the firmware.

### Turn on more features

Add a line to your keymap's `rules.mk`:

| Line | Feature |
|---|---|
| `CAPS_WORD_ENABLE = yes` | [Caps Word](https://docs.qmk.fm/features/caps_word): capitals for one word only; put `CW_TOGG` on a key |
| `COMBO_ENABLE = yes` | [Combos](https://docs.qmk.fm/features/combo): two keys pressed together act as another key |
| `CONSOLE_ENABLE = yes` | Messages for `qmk console`, see below |

There are 56 KB for the firmware, and the default one uses about 25 KB.

### Doubled letters (debouncing)

A switch's contacts bounce for a few milliseconds when pressed or released, and the
firmware ignores changes shorter than `DEBOUNCE` milliseconds. This keyboard uses
10 ms with a separate timer per key, set in `config.h` and `rules.mk` in
`keyboards/logitech/g413_carbon/`. If a worn key still types twice, raise it in
steps, for example to 15 or 20; higher values add a slight delay. See QMK's
[debounce documentation](https://docs.qmk.fm/feature_debounce_type) for the other
methods.

### Backlight levels

Edit `backlight` in `keyboard.json`: `levels` is the number of brightness steps and
`default` is the starting state. The keyboard remembers the last brightness, so
`default` only applies when no settings are saved.

## Using `qmk console`

The console shows text messages sent by the firmware over USB. It is the quickest
way to find out why something does not work.

1. Add this line to your keymap's `rules.mk`. The `default` keymap does not have it,
   so `qmk console` shows nothing there:

   ```make
   CONSOLE_ENABLE = yes
   ```

2. Flash your keymap.
3. Run `qmk console` in a terminal and leave it open. It reconnects by itself when
   the keyboard restarts.

### Show every key press

Add the `include` below the one at the top of `keymap.c`:

```c
#include "print.h"
```

Then print each key from `process_record_user`. If you already have that function,
add only the `uprintf` line to it:

```c
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    uprintf("key 0x%04X row %u col %u %s\n", keycode, record->event.key.row, record->event.key.col, record->event.pressed ? "down" : "up");
    return true;
}
```

The row and column match the numbering in [matrix-map.md](matrix-map.md).

> [!WARNING]
> This prints everything you type, including passwords. Remove it when you finish.

### Show QMK's own messages

QMK can print its internal debug messages too. Put `DB_TOGG` on a key to turn them
on and off, or turn them on at every start:

```c
void keyboard_post_init_user(void) {
    debug_enable = true;
    debug_matrix = true; // also print the key matrix when it changes
}
```

### If the console shows nothing

* `qmk console -l` does not list the keyboard: the firmware was built without
  `CONSOLE_ENABLE = yes`, or the keyboard is in the bootloader. With the console on,
  this prints `3`; without it, `2`:

  ```sh
  lsusb -d feed:0415 -v 2>/dev/null | grep -c bInterfaceNumber
  ```

* Permission errors: check the udev rule in [install.md](install.md), then replug the
  keyboard.
* The keyboard is listed but prints nothing: `uprintf` always prints, but QMK's own
  messages need debugging turned on, as above.

## Finding pins with the test firmwares

Useful when porting a similar keyboard. Flash one, then run `qmk console`:

* **`discovery`**: press one key at a time. `DOWN B3>C5` means that the key connects
  pins B3 and C5.
* **`leds`**: Right / Left select a pin, S blinks it strongly, W weakly, Up / Down
  hold it high / low, Space releases it, and Esc starts the bootloader.

Flash `default` to return to normal use. In `leds`, press Esc alone to start the
bootloader; in `discovery`, hold Esc while plugging in.
