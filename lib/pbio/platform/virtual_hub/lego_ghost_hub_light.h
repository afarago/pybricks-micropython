// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Pybricks Authors / lego-ghost-hub
//
// Status light HSV readout for virtualhub / wasmhub tests and UI.

#ifndef _LEGO_GHOST_HUB_LIGHT_H_
#define _LEGO_GHOST_HUB_LIGHT_H_

#include <stdint.h>

/** Packed pbio_color_t HSV value (0xHHHHSSVV), 0 when off. */
uint32_t lego_ghost_hub_light_get_hsv(void);

#endif // _LEGO_GHOST_HUB_LIGHT_H_
