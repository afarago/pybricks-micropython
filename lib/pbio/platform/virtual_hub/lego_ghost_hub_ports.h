// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Pybricks Authors / lego-ghost-hub
//
// Shared LEGO_GHOST_HUB_PORTS map for virtualhub (PUPDevice + motor sim + sensors).

#ifndef _LEGO_GHOST_HUB_PORTS_H_
#define _LEGO_GHOST_HUB_PORTS_H_

#include <stdbool.h>
#include <stdint.h>

#include <pbio/port.h>
#include <lego/device.h>

/** Ensure the port map is loaded (from live file and/or LEGO_GHOST_HUB_PORTS). */
void lego_ghost_hub_ports_ensure_loaded(void);

/** Re-read LEGO_GHOST_HUB_PORTS_LIVE (or env) even if already loaded. */
void lego_ghost_hub_ports_reload(void);

/**
 * Configured PUP type id for a port (0 = empty).
 * Re-checks the live file so lego-ghost-hub can hot-update attachments.
 */
uint16_t lego_ghost_hub_port_type_id(pbio_port_id_t port_id);

/**
 * Ask JS (`Module.onPortRequested(portIndex, requestedTypeId, currentTypeId)`)
 * whether to attach/switch a device on `port_id`. Returns the resulting type id.
 */
uint16_t lego_ghost_hub_port_request_type_id(pbio_port_id_t port_id, uint16_t requested_type_id);

/** True if type_id is a known encoded / DC motor PUP id. */
bool lego_ghost_hub_type_is_motor(uint16_t type_id);

/**
 * Type id to expose to the motor/counter sim for this port.
 * Non-motors and empty → LEGO_DEVICE_TYPE_ID_NONE so Motor() raises ENODEV.
 */
lego_device_type_id_t lego_ghost_hub_port_motor_type_id(pbio_port_id_t port_id);

#endif // _LEGO_GHOST_HUB_PORTS_H_
