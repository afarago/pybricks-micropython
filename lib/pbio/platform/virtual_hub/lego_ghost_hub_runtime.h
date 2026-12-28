// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Pybricks Authors / lego-ghost-hub

#pragma once

#include <stdbool.h>
#include <stdint.h>

/** When true, virtual-hub WASM skips wall-clock waits during wait() and drivebase motion. */
bool lego_ghost_hub_fast_exec_enabled(void);

void lego_ghost_hub_set_fast_exec(bool enabled);

/** Synthetic clock used while fast-exec is active (decoupled from wall time). */
uint32_t lego_ghost_hub_fast_exec_clock_ms(void);

void lego_ghost_hub_fast_exec_reset_clock(void);

void lego_ghost_hub_fast_exec_advance_ms(uint32_t ms);

/** Advances the synthetic clock by one control loop tick while fast-exec is active. */
void lego_ghost_hub_fast_exec_vm_tick(void);
