// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef KYRIA_SIM
uint32_t k_now(void);
#define RAM_FN
#else
#define RAM_FN __attribute__((section(".time_critical.kyria"), noinline))
static inline uint32_t k_now(void) { return *(volatile uint32_t *)0x40054028u; } // TIMERAWL
#endif

static inline bool due(uint32_t now, uint32_t deadline) { return (int32_t)(now - deadline) >= 0; }
static inline uint32_t acquire(const volatile uint32_t *p) {
    return __atomic_load_n(p, __ATOMIC_ACQUIRE);
}
static inline void publish(volatile uint32_t *p, uint32_t x) {
    __atomic_store_n(p, x, __ATOMIC_RELEASE);
}
typedef struct { uint32_t state, when, seq; } transition_t;

// Volatile session settings, primary is authoritative. Start at the recovery rate and negotiate the preferred mode after contact.
enum { DEFER_PRESS = 4, SCREEN_OFF = 8, SCREEN_STATS = 16, SCREEN_MASK = 24, SPEED_MASK = 96 };
enum { KYRIA_DEFAULT_MODE = 2u << 5 };
_Static_assert((230400u << (KYRIA_DEFAULT_MODE >> 5)) == 921600u, "operating baud");
static inline bool valid_mode(uint8_t x) {
    return x < 96 && (x & SCREEN_MASK) != SCREEN_MASK;
}
static inline unsigned settling(uint8_t x) {
    return (x & 2) ? ((x & 1) ? 5 : 10) : ((x & 1) ? 30 : 20);
}
uint8_t mode_get(void);
void mode_apply(uint8_t mode);
bool k_primary(void);
bool k_left(void);
void scanner_start(bool left);
bool scanner_park(void);
void scanner_resume(void);
void scanner_stop(void);
void k_report(bool sent);
void k_end(void);
bool k_obsolete(uint16_t code);
bool link_connected(void);
void screen_service(bool activity);
void screen_suspend(void);
void k_suspend_tick(void);
void k_usb_prepare(unsigned ep);
void k_usb_post(unsigned ep);
void k_usb_complete(unsigned ep);
void k_usb_reset(unsigned ep);
bool input_waiting(void);
uint32_t k_hand(bool left);
bool gaming_nkro(void);
uint8_t gaming_mods(void);
void gaming_batch(const uint8_t *last);
bool gaming_skip(uint8_t row,uint8_t col);
void gaming_overlay(uint8_t *report,unsigned n,bool bits);
bool gaming_idle(void);
void gaming_suspend(void);
void gaming_resume(void);
bool game_active(void);
bool game_pass(uint8_t previous[8],bool maintenance);
void k_usb_launch(unsigned ep);
