// SPDX-License-Identifier: GPL-2.0-or-later
#include "scan/scan.h"
#include "metrics/metrics.h"
#ifdef KYRIA_SIM
#define __DSB() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#else
#include "hal.h"
#include "bootloader.h"
#include "hardware/structs/psm.h"
#endif

static bool launched;
static volatile uint32_t session, hold_request, parked;
static uint32_t pause_start, generation;

RAM_FN uint8_t mode_get(void) { return acquire(&session); }
void mode_apply(uint8_t mode) {
    if (!valid_mode(mode) || mode == mode_get()) return;
    INC(ConfigChanges);
    publish(&session, mode);
}

// Core 1 checks this with all rows released. This entire handshake, including
// both memory barriers and the return side, must stay in SRAM.
RAM_FN bool scan_checkpoint(void) {
    uint32_t ticket = acquire(&hold_request);
    if (!ticket) return false;
    __DSB();
#ifndef KYRIA_SIM
    __ISB();
#endif
    publish(&parked, ticket);
    while (acquire(&hold_request) == ticket) __asm volatile("nop");
    publish(&parked, 0);
    return true;
}
#ifdef KYRIA_SIM
void scanner_start(bool left) { (void)left; launched = true; }
#else
static bool hand;
static volatile uint32_t started;
extern uint32_t __c1_process_stack_end__, _vectors;
static void core1_entry(void) __attribute__((noreturn, used));
static void core1_entry(void) {
    __disable_irq();
    SysTick->CTRL = 0;
    NVIC->ICER[0] = ~0u;
    NVIC->ICPR[0] = ~0u;
    __DMB();
    publish(&started, 1);
    scan_run(hand);
}

void scanner_start(bool left) {
    hand = left;
    const uint32_t cmd[] = {0, 0, 1, (uintptr_t)&_vectors,
        (uintptr_t)&__c1_process_stack_end__, (uintptr_t)core1_entry};
    // ChibiOS enables FIFO IRQ 15 even when RP_CORE1_START is false. It would
    // drain the ROM echoes. Mask it only for launch and leave SMP to Core 0.
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    __DMB();
    uint32_t until = k_now() + 25000;
    for (unsigned i = 0; i < 6;) {
        if (!cmd[i]) fifoFlushRead();
        while (!fifoIsWriteNotFull()) if (due(k_now(), until)) goto failed;
        SIO->FIFO_WR = cmd[i];
        __SEV();
        while (!fifoIsReadNotEmpty()) if (due(k_now(), until)) goto failed;
        i = SIO->FIFO_RD == cmd[i] ? i + 1 : 0;
        if (due(k_now(), until)) goto failed;
    }
    while (!acquire(&started)) if (due(k_now(), until)) goto failed;
    launched = true;
    __set_PRIMASK(primask);
    return;
failed:
    hw_set_bits(&psm_hw->frce_off, PSM_FRCE_OFF_PROC1_BITS);
    __set_PRIMASK(primask);
    bootloader_jump();
}
#endif

bool scanner_park(void) {
    if (!launched) return true;
    pause_start = k_now();
    if (!++generation) ++generation;
    publish(&hold_request, generation);
    while (acquire(&parked) != generation) {
        if (k_now() - pause_start >= 5000) {
            publish(&hold_request, 0);
            return false; // no acknowledgement means no flash write
        }
    }
    __DSB();
    return true;
}
void scanner_resume(void) {
    if (!launched) return;
    __DSB();
    publish(&hold_request, 0);
    metrics_flash(k_now() - pause_start);
}
#ifndef KYRIA_SIM
void scanner_stop(void) {
    if (!launched) return;
    if (!scanner_park()) hw_set_bits(&psm_hw->frce_off, PSM_FRCE_OFF_PROC1_BITS);
}
#endif
