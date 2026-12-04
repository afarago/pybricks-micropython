// SPDX-License-Identifier: MIT
// Copyright (c) 2025 The Pybricks Authors

#include <signal.h>
#ifndef _WIN32
#include <sys/select.h>
#else
#include <windows.h>
#endif

#include <pbio/config.h>
#include <pbio/os.h>

#include "py/runtime.h"
#include "py/mphal.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

#include "lego_ghost_hub_runtime.h"

static uint32_t fast_exec_poll_count;

pbio_os_irq_flags_t pbio_os_hook_disable_irq(void) {
    return 0;
}

void pbio_os_hook_enable_irq(pbio_os_irq_flags_t flags) {
    (void)flags;
}

void pbio_os_hook_wait_for_interrupt(pbio_os_irq_flags_t flags) {
    (void)flags;
    if (lego_ghost_hub_fast_exec_enabled()) {
        lego_ghost_hub_fast_exec_advance_ms(PBIO_CONFIG_CONTROL_LOOP_TIME_MS);
        pbio_os_request_poll();
        while (pbio_os_run_processes_once()) {
        }
        if (++fast_exec_poll_count % 64U == 0U) {
            MP_THREAD_GIL_EXIT();
            emscripten_sleep(0);
            MP_THREAD_GIL_ENTER();
        }
    } else {
        MP_THREAD_GIL_EXIT();
        emscripten_sleep(1);
        MP_THREAD_GIL_ENTER();
    }
    pbio_os_request_poll();
}

#elif defined(_WIN32)

pbio_os_irq_flags_t pbio_os_hook_disable_irq(void) {
    return 0;
}

void pbio_os_hook_enable_irq(pbio_os_irq_flags_t flags) {
    (void)flags;
}

void pbio_os_hook_wait_for_interrupt(pbio_os_irq_flags_t flags) {
    (void)flags;
    MP_THREAD_GIL_EXIT();
    Sleep(1);
    MP_THREAD_GIL_ENTER();
    pbio_os_request_poll();
}

#elif PBDRV_CONFIG_CLOCK_TEST
#include <pbdrv/../../drv/clock/clock_test.h>

pbio_os_irq_flags_t pbio_os_hook_disable_irq(void) {
    sigset_t sigmask;
    sigemptyset(&sigmask);
    return sigmask;
}

void pbio_os_hook_enable_irq(pbio_os_irq_flags_t flags) {
}

void pbio_os_hook_wait_for_interrupt(pbio_os_irq_flags_t flags) {
    // All events have been handled at this time. Advance the clock
    // and continue immediately.
    pbio_test_clock_tick(1);
}

#else

pbio_os_irq_flags_t pbio_os_hook_disable_irq(void) {
    sigset_t sigmask;
    sigfillset(&sigmask);
    sigset_t origmask;
    pthread_sigmask(SIG_SETMASK, &sigmask, &origmask);
    return origmask;
}

void pbio_os_hook_enable_irq(pbio_os_irq_flags_t flags) {
    sigset_t origmask = (sigset_t)flags;
    pthread_sigmask(SIG_SETMASK, &origmask, NULL);
}

void pbio_os_hook_wait_for_interrupt(pbio_os_irq_flags_t flags) {

    struct timespec timeout = {
        .tv_sec = 0,
        .tv_nsec = 100000,
    };
    // "sleep" with "interrupts" enabled
    sigset_t origmask = flags;
    MP_THREAD_GIL_EXIT();
    pselect(0, NULL, NULL, NULL, &timeout, &origmask);
    MP_THREAD_GIL_ENTER();

    // There is a new timer event to handle.
    pbio_os_request_poll();
}

#endif
