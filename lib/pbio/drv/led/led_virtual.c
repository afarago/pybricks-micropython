// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Pybricks Authors / lego-ghost-hub

#include <pbdrv/config.h>

#if PBDRV_CONFIG_LED_VIRTUAL

#include <stdint.h>

#include <pbio/color.h>

#include "led.h"
#include "led_virtual.h"
#include "lego_ghost_hub_light.h"

static pbio_color_t status_light_hsv = PBIO_COLOR_NONE;

static pbio_error_t pbdrv_led_virtual_set_hsv(pbdrv_led_dev_t *dev, pbio_color_t hsv) {
    (void)dev;
    status_light_hsv = hsv;
    return PBIO_SUCCESS;
}

static const pbdrv_led_funcs_t pbdrv_led_virtual_funcs = {
    .set_hsv = pbdrv_led_virtual_set_hsv,
};

void pbdrv_led_virtual_init(pbdrv_led_dev_t *devs) {
    status_light_hsv = PBIO_COLOR_NONE;
    devs[0].funcs = &pbdrv_led_virtual_funcs;
}

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#define LEGO_GHOST_HUB_KEEPALIVE EMSCRIPTEN_KEEPALIVE
#else
#define LEGO_GHOST_HUB_KEEPALIVE __attribute__((used))
#endif

LEGO_GHOST_HUB_KEEPALIVE
uint32_t lego_ghost_hub_light_get_hsv(void) {
    return (uint32_t)status_light_hsv;
}

#endif // PBDRV_CONFIG_LED_VIRTUAL
