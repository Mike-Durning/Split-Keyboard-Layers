// SPDX-License-Identifier: GPL-2.0-or-later
// Adapted from QMK serial_vendor.c, Copyright 2022 Stefan Kerkmann.
#include "hal.h"
#include "gpio.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "split/wire.h"
#include "split/turn.h"
#include <string.h>

_Static_assert(SOFT_SERIAL_PIN == 1, "Kyria TRS must use D2/GP1");
enum { PIN = SOFT_SERIAL_PIN, RING = 128 };
static unsigned tx, rx, tx_pc, rx_pc;
static volatile uint32_t written, read_at, faults, transmitting;
static uint32_t handled, cursor;
static bool automatic, recovering;
static volatile uint32_t tx_end;
static volatile uint32_t handoffs, late32, late64, backlog, peak_lag, aborts;
bool line_automatic(void) { return automatic && !recovering; }
void line_snapshot(uint8_t *dst) {
    nvicDisableVector(RP_PIO0_IRQ_0_NUMBER);
    uint32_t v[6] = {handoffs, late32, late64, backlog, peak_lag, aborts};
    nvicEnableVector(RP_PIO0_IRQ_0_NUMBER, CORTEX_MAX_KERNEL_PRIORITY);
    memcpy(dst, v, sizeof(v));
}
uint32_t line_tx_end(void) { return acquire(&tx_end); }
static uint8_t bytes[RING];
static uint32_t arrivals[RING];
static frame_t sending;

// Same inverted OE and receive bias as the Elite-Pi half-duplex vendor driver.
// Direction bits are sent LSB first. FIFO bit 8 marks the last byte. Stop
// lasts 6+1+1+1 ticks between bytes. Flag 4 starts hardware turnaround.
static const uint16_t output[] = {
    0x9fa0, // pull block side 1 [7] (idle lead-in on first byte only)
    0xf727, // set x, 7 side 0 [7]
    0x6081, // out pindirs, 1
    0x0642, // jmp x--, 2 [6]
    0x7d41, // out y, 1 side 1 [5]
    0x0068, // jmp !y, 8
    0xc004, // irq 4 (only the final byte)
    0x0007, // jmp 7 (park without another side-set)
    0x98a0, // pull block side 1
    0x0001  // jmp 1 (one extra high tick)
};
static const uint16_t input[] = {
    0x20c6, // wait 1 irq 6 (entered once after TX, never between bytes)
    0x2020, 0xea27, 0x4001, 0x0643, 0x00c9, 0xc020, 0x20a0, 0x0001, 0x8020
};
static const pio_program_t tx_code = {output, 10, -1};
static const pio_program_t rx_code = {input, 10, -1};

static void receive_mode(void) {
    pio_sm_set_enabled(pio0, tx, false);
    pio_interrupt_clear(pio0, 1);
    pio_sm_exec(pio0, tx, pio_encode_set(pio_pindirs, 1));
    gpio_set_drive_strength(PIN, GPIO_DRIVE_STRENGTH_2MA);
    pio_sm_exec(pio0, tx, pio_encode_set(pio_pins, 1));
    pio_sm_exec(pio0, tx, pio_encode_set(pio_pindirs, 0));
    pio_sm_restart(pio0, rx);
    pio_sm_exec(pio0, rx, pio_encode_jmp(rx_pc + 1));
    pio_sm_set_enabled(pio0, rx, true);
    publish(&transmitting, 0);
}

static void feed(void) {
    while (cursor < sending.n && !pio_sm_is_tx_fifo_full(pio0, tx)) {
        uint32_t data = sending.b[cursor++];
        pio_sm_put(pio0, tx, data | (cursor == sending.n ? 256u : 0u));
    }
    pio_set_irq0_source_enabled(pio0, pis_sm0_tx_fifo_not_full + tx, cursor < sending.n);
}

OSAL_IRQ_HANDLER(RP_PIO0_IRQ_0_HANDLER) {
    OSAL_IRQ_PROLOGUE();
    if (pio_interrupt_get(pio0, 0)) {
        faults++;
        pio_interrupt_clear(pio0, 0);
    }
    if (pio_interrupt_get(pio0, 1)) {
        uint32_t now = k_now();
        if (automatic) {
            // RX may already hold bytes. Never clear, restart or disable it.
            pio_interrupt_clear(pio0, 1);
            uint32_t edge = turn_boundary(), lag = now - edge;
            publish(&tx_end, edge);
            handoffs++;
            if (lag >= 32) late32++;
            if (lag >= 64) late64++;
            if (!pio_sm_is_rx_fifo_empty(pio0, rx)) backlog++;
            if (lag > peak_lag) peak_lag = lag;
            publish(&transmitting, 0);
        } else {
            publish(&tx_end, now);
            receive_mode();
        }
    }
    if (transmitting && cursor < sending.n) feed();
    for (unsigned i = 0; i < 8 && !pio_sm_is_rx_fifo_empty(pio0, rx); i++) {
        uint8_t b = pio_sm_get(pio0, rx) >> 24;
        uint32_t w = written;
        if (w - acquire(&read_at) < RING) {
            bytes[w % RING] = b;
            arrivals[w % RING] = k_now();
            publish(&written, w + 1);
        } else faults++;
    }
    OSAL_IRQ_EPILOGUE();
}

bool line_fault(void) {
    uint32_t n = acquire(&faults);
    if (n == handled) return false;
    handled = n;
    return true;
}
bool line_read(uint8_t *b, uint32_t *arrival) {
    uint32_t r = read_at;
    if (r == acquire(&written)) return false;
    *b = bytes[r % RING];
    *arrival = arrivals[r % RING];
    publish(&read_at, r + 1);
    return true;
}
bool line_idle(void) { return !acquire(&transmitting); }
void line_abort(void) {
    nvicDisableVector(RP_PIO0_IRQ_0_NUMBER);
    pio_set_irq0_source_enabled(pio0, pis_sm0_tx_fifo_not_full + tx, false);
    pio_sm_set_enabled(pio0, tx, false);
    pio_sm_set_enabled(pio0, rx, false);
    aborts++;
    if (automatic) {
        turn_cancel();
        recovering = !turn_recover();
    }
    pio_sm_clear_fifos(pio0, tx);
    pio_sm_clear_fifos(pio0, rx);
    pio_interrupt_clear(pio0, 0);
    publish(&read_at, written);
    receive_mode();
    nvicEnableVector(RP_PIO0_IRQ_0_NUMBER, CORTEX_MAX_KERNEL_PRIORITY);
}
void line_speed(unsigned index) {
    float div = (float)clock_get_hz(clk_sys) / (8u * (230400u << index));
    pio_sm_set_clkdiv(pio0, tx, div);
    pio_sm_set_clkdiv(pio0, rx, div);
}
void line_send(const frame_t *f) {
    // Called only from the foreground after the peer's stop bit and guard time.
    if (recovering) {
        if (!turn_recover()) return;
        recovering = false;
    }
    sending = *f;
    cursor = 0;
    nvicDisableVector(RP_PIO0_IRQ_0_NUMBER);
    pio_sm_set_enabled(pio0, rx, false);
    pio_sm_set_enabled(pio0, tx, false);
    pio_sm_exec(pio0, tx, pio_encode_set(pio_pindirs, 1));
    pio_sm_exec(pio0, tx, pio_encode_set(pio_pins, 0));
    gpio_set_drive_strength(PIN, GPIO_DRIVE_STRENGTH_12MA);
    pio_sm_restart(pio0, tx);
    pio_sm_exec(pio0, tx, pio_encode_jmp(tx_pc));
    if (automatic) {
        pio_sm_restart(pio0, rx);
        pio_sm_exec(pio0, rx, pio_encode_jmp(rx_pc));
        pio_sm_set_enabled(pio0, rx, true);
        turn_arm();
    }
    publish(&transmitting, 1);
    feed();
    pio_sm_set_enabled(pio0, tx, true);
    nvicEnableVector(RP_PIO0_IRQ_0_NUMBER, CORTEX_MAX_KERNEL_PRIORITY);
}

void line_init(void) {
    hal_lld_peripheral_unreset(RESETS_ALLREG_PIO0);
    tx = pio_claim_unused_sm(pio0, true);
    rx = pio_claim_unused_sm(pio0, true);
    tx_pc = pio_add_program(pio0, &tx_code);
    rx_pc = pio_add_program(pio0, &rx_code);
    pio_sm_config t = pio_get_default_sm_config(), r = pio_get_default_sm_config();
    sm_config_set_wrap(&t, tx_pc, tx_pc + 9);
    sm_config_set_set_pins(&t, PIN, 1);
    sm_config_set_sideset(&t, 2, true, true);
    sm_config_set_out_shift(&t, true, false, 32);
    sm_config_set_out_pins(&t, PIN, 1);
    sm_config_set_sideset_pins(&t, PIN);
    sm_config_set_fifo_join(&t, PIO_FIFO_JOIN_TX);
    sm_config_set_wrap(&r, rx_pc + 1, rx_pc + 9);
    sm_config_set_in_pins(&r, PIN);
    sm_config_set_jmp_pin(&r, PIN);
    sm_config_set_in_shift(&r, true, false, 32);
    sm_config_set_fifo_join(&r, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio0, tx, tx_pc, &t);
    pio_sm_init(pio0, rx, rx_pc, &r);
    automatic = turn_init(PIN);
    // If DMA is unavailable keep typing over the IRQ path and refuse H timing.
    if (!automatic) pio0->instr_mem[tx_pc + 6] = pio_encode_irq_set(false, 1);
    line_speed(0);
    receive_mode();
    palSetLineMode(PIN, PAL_MODE_ALTERNATE_PIO0 | PAL_RP_PAD_PUE | PAL_RP_PAD_SLEWFAST |
                        PAL_RP_PAD_DRIVE2 | PAL_RP_IOCTRL_OEOVER_DRVINVPERI);
    pio_set_irq0_source_enabled(pio0, pis_sm0_rx_fifo_not_empty + rx, true);
    pio_set_irq0_source_enabled(pio0, pis_interrupt0, true);
    pio_set_irq0_source_enabled(pio0, pis_interrupt1, true);
    nvicEnableVector(RP_PIO0_IRQ_0_NUMBER, CORTEX_MAX_KERNEL_PRIORITY);
}
