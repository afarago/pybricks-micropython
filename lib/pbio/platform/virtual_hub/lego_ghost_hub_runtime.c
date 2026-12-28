// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Pybricks Authors / lego-ghost-hub

#include "lego_ghost_hub_runtime.h"

#include <pbio/config.h>
#include <pbsys/telemetry.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

static bool fast_exec_enabled;
static uint32_t synthetic_clock_ms;

bool lego_ghost_hub_fast_exec_enabled(void) {
    return fast_exec_enabled;
}

uint32_t lego_ghost_hub_fast_exec_clock_ms(void) {
    return synthetic_clock_ms;
}

static void seed_synthetic_clock(void) {
    #if defined(__EMSCRIPTEN__)
    synthetic_clock_ms = (uint32_t)emscripten_get_now();
    #else
    synthetic_clock_ms = 0;
    #endif
    // pbio motor_process seeds its timer from clock_ms - CONTROL_LOOP_TIME_MS.
    if (synthetic_clock_ms < PBIO_CONFIG_CONTROL_LOOP_TIME_MS * 2U) {
        synthetic_clock_ms = PBIO_CONFIG_CONTROL_LOOP_TIME_MS * 2U;
    }
}

void lego_ghost_hub_fast_exec_reset_clock(void) {
    seed_synthetic_clock();
}

void lego_ghost_hub_fast_exec_advance_ms(uint32_t ms) {
    synthetic_clock_ms += ms;
}

void lego_ghost_hub_fast_exec_vm_tick(void) {
    if (!fast_exec_enabled) {
        return;
    }
    synthetic_clock_ms += PBIO_CONFIG_CONTROL_LOOP_TIME_MS;
}

void lego_ghost_hub_set_fast_exec(bool enabled) {
    if (enabled) {
        seed_synthetic_clock();
    }
    fast_exec_enabled = enabled;
}

#if defined(__EMSCRIPTEN__)

EMSCRIPTEN_KEEPALIVE
void lego_ghost_hub_set_fast_exec_export(int enabled) {
    lego_ghost_hub_set_fast_exec(enabled != 0);
}

EMSCRIPTEN_KEEPALIVE
void lego_ghost_hub_telemetry_set_level(uint8_t level) {
    uint8_t cmd[2] = { PBSYS_TELEMETRY_COMMAND_SET_LEVEL, level };
    pbsys_telemetry_write_data(cmd, sizeof(cmd));
}

#endif
