// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Pybricks Authors / lego-ghost-hub
//
// EMSCRIPTEN exports for DriveBase state and integrated world pose (virtual hub).

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include <pbio/drivebase.h>
#include <pbio/error.h>

#if defined(__EMSCRIPTEN__)

#include <emscripten.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    bool initialized;
    int32_t last_distance;
    float x;
    float y;
    float theta;
} lego_ghost_hub_trace_state_t;

static lego_ghost_hub_trace_state_t trace_states[PBIO_CONFIG_NUM_DRIVEBASES];

static void trace_integrate(uint8_t index, pbio_drivebase_t *db) {
    int32_t distance;
    int32_t drive_speed;
    int32_t angle;
    int32_t turn_rate;

    if (pbio_drivebase_get_state_user(db, &distance, &drive_speed, &angle, &turn_rate) != PBIO_SUCCESS) {
        return;
    }

    lego_ghost_hub_trace_state_t *ts = &trace_states[index];

    if (!ts->initialized) {
        ts->last_distance = distance;
        ts->x = 0.0f;
        ts->y = 0.0f;
        ts->theta = (float)angle;
        ts->initialized = true;
        return;
    }

    const int32_t delta_distance = distance - ts->last_distance;
    ts->theta = (float)angle;

    const float theta_rad = ts->theta * ((float)M_PI / 180.0f);
    ts->x += (float)delta_distance * sinf(theta_rad);
    ts->y += (float)delta_distance * cosf(theta_rad);
    ts->last_distance = distance;
}

EMSCRIPTEN_KEEPALIVE
int lego_ghost_hub_drivebase_is_active(uint8_t index) {
    if (index >= PBIO_CONFIG_NUM_DRIVEBASES) {
        return 0;
    }
    return pbio_drivebase_is_active(index) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE
int lego_ghost_hub_drivebase_get_state(
    uint8_t index,
    int32_t *distance,
    int32_t *drive_speed,
    int32_t *angle,
    int32_t *turn_rate
) {
    pbio_drivebase_t *db = NULL;

    if (
        index >= PBIO_CONFIG_NUM_DRIVEBASES ||
        !distance || !drive_speed || !angle || !turn_rate ||
        !pbio_drivebase_is_active(index) ||
        pbio_drivebase_get_by_index(index, &db) != PBIO_SUCCESS
    ) {
        return -1;
    }

    if (pbio_drivebase_get_state_user(db, distance, drive_speed, angle, turn_rate) != PBIO_SUCCESS) {
        return -1;
    }

    return 0;
}

EMSCRIPTEN_KEEPALIVE
void lego_ghost_hub_drivebase_trace_reset(uint8_t index) {
    if (index >= PBIO_CONFIG_NUM_DRIVEBASES) {
        return;
    }

    trace_states[index].initialized = false;
    trace_states[index].last_distance = 0;
    trace_states[index].x = 0.0f;
    trace_states[index].y = 0.0f;
    trace_states[index].theta = 0.0f;
}

EMSCRIPTEN_KEEPALIVE
int lego_ghost_hub_drivebase_trace_get_pose(uint8_t index, float *x, float *y, float *theta) {
    pbio_drivebase_t *db = NULL;

    if (
        index >= PBIO_CONFIG_NUM_DRIVEBASES || !x || !y || !theta ||
        !pbio_drivebase_is_active(index) ||
        pbio_drivebase_get_by_index(index, &db) != PBIO_SUCCESS
    ) {
        return -1;
    }

    trace_integrate(index, db);

    const lego_ghost_hub_trace_state_t *ts = &trace_states[index];
    *x = ts->x;
    *y = ts->y;
    *theta = ts->theta;
    return 0;
}

#endif // __EMSCRIPTEN__
