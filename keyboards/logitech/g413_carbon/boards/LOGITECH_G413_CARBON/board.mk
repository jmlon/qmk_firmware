# Generic STM32 GPIO/clock init code from ChibiOS; the pin defaults come from
# this directory's board.h.
BOARDSRC = $(CHIBIOS)/os/hal/boards/ST_NUCLEO64_L152RE/board.c
BOARDINC = $(BOARD_PATH)/boards/LOGITECH_G413_CARBON

ALLCSRC += $(BOARDSRC)
ALLINC  += $(BOARDINC)
