CONSOLE_ENABLE = yes

# Discovery drives the pins itself: replace the real matrix with a no-op one.
CUSTOM_MATRIX = lite
SRC += matrix.c
BACKLIGHT_ENABLE = no
