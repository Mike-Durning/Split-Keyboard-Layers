// SPDX-License-Identifier: GPL-2.0-or-later
#include "hal.h"
#include "gpio.h"
#include "chibios_config.h"
#include "hardware/structs/i2c.h"
#include "hardware/resets.h"
#include "hardware/clocks.h"
#include "display/bus.h"
#include <string.h>

// One I2C1 owner. Reuse the stock SSD1306 command streams and snapshot
// each dirty block so later framebuffer changes cannot alter in-flight data.
typedef struct { uint8_t data[65], n; } transfer_t;
static transfer_t fifo[8];
static uint32_t head, tail, start;
static uint8_t offset;
static bool starting, failed;

void bus_restart(void) {
    head = tail = offset = 0;
    failed = false;
    starting = true;
    reset_block(RESETS_RESET_I2C1_BITS);
    hw_clear_bits(&resets_hw->reset, RESETS_RESET_I2C1_BITS);
    start = k_now();
}
void oled_driver_init(void) {
    palSetLineMode(I2C1_SDA_PIN, I2C1_SDA_PAL_MODE);
    palSetLineMode(I2C1_SCL_PIN, I2C1_SCL_PAL_MODE);
    bus_restart();
}
static void configure(void) {
    i2c_hw_t *p = i2c1_hw;
    uint32_t clk = clock_get_hz(clk_sys);
    unsigned ticks = (clk + 200000) / 400000;
    unsigned low = ticks * 3 / 5;
    p->enable = 0;
    p->intr_mask = 0;
    p->con = I2C_IC_CON_MASTER_MODE_BITS | I2C_IC_CON_IC_SLAVE_DISABLE_BITS |
             I2C_IC_CON_IC_RESTART_EN_BITS | I2C_IC_CON_TX_EMPTY_CTRL_BITS |
             (I2C_IC_CON_SPEED_VALUE_FAST << I2C_IC_CON_SPEED_LSB);
    p->fs_scl_hcnt = ticks - low;
    p->fs_scl_lcnt = low;
    p->fs_spklen = low / 16;
    p->sda_hold = clk * 3 / 10000000 + 1;
    p->tar = 0x3c;
    p->enable = 1;
    starting = false;
}
bool bus_room(void) { return !failed && head - tail <= 4; }
bool bus_flush(void) { return head == tail; }
static bool submit(const uint8_t *p, unsigned n, bool data) {
    if (head - tail >= 8 || !n || n + data > 65) {
        failed = true;
        return false;
    }
    transfer_t *t = &fifo[head++ % 8];
    if (data) t->data[0] = 0x40;
    memcpy(t->data + data, p, n);
    t->n = n + data;
    return true;
}
bool oled_send_cmd(const uint8_t *p, uint16_t n) { return submit(p, n, false); }
bool oled_send_data(const uint8_t *p, uint16_t n) { return submit(p, n, true); }

enum bus_event bus_step(uint32_t now) {
    if (failed) return FAULT;
    if (starting) {
        if (!(resets_hw->reset_done & RESETS_RESET_I2C1_BITS))
            return now - start > 4000 ? EXPIRED : BUSY;
        configure();
    }
    if (bus_flush()) return IDLE;
    transfer_t *t = &fifo[tail % 8];
    i2c_hw_t *p = i2c1_hw;
    unsigned flags = p->raw_intr_stat;
    if (flags & (I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS | I2C_IC_RAW_INTR_STAT_TX_OVER_BITS)) {
        (void)p->clr_intr;
        return FAULT;
    }
    if (flags & I2C_IC_RAW_INTR_STAT_STOP_DET_BITS) {
        (void)p->clr_stop_det;
        if (offset != t->n) return FAULT;
        tail++;
        offset = 0;
        return COMPLETE;
    }
    if (!offset) start = now;
    if (now - start > 4000) return EXPIRED;
    for (unsigned i = 0; i < 12 && offset < t->n && p->txflr < 16; i++) {
        uint32_t byte = t->data[offset++];
        if (offset == t->n) byte |= I2C_IC_DATA_CMD_STOP_BITS;
        p->data_cmd = byte;
    }
    return BUSY;
}
