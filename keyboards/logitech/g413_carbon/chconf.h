// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// The L1 has no 32-bit timer on Cat.2 parts, so the system tick runs on the
// 16-bit TIM2 (see STM32_ST_USE_TIMER in mcuconf.h).
#define CH_CFG_ST_RESOLUTION 16
#define CH_CFG_ST_FREQUENCY 10000

#include_next <chconf.h>
