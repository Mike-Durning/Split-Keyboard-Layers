// SPDX-License-Identifier: GPL-2.0-or-later
#include "hal.h"
#include "rp_dma.h"
#include "gpio.h"
#include "hardware/pio.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/padsbank0.h"
#include "split/turn.h"

// PIO0's two UART FIFOs stay joined (8 words each). A third machine has
// a private RX FIFO used only as a one-word request to the DMA controller.
// The control program runs at clk_sys. It never sees any packet contents.
static const uint16_t handoff[] = {
    0x20c4, // wait 1 irq 4       at last stop, TX has released GP1
    0xe023, // set x, 3
    0xa0c1, // mov isr, x
    0x4064, // in null, 4         shift left to produce only the drive mask
    0x8020, // push block         pace the pad clear, timestamp, ready chain
    0x20c5, // wait 1 irq 5       final DMA write acknowledges completion
    0xe001, // set pins, 1        preload high while still high impedance
    0xe080, // set pindirs, 0     inverted OE enables the weak receive bias
    0xc006, // irq 6              release RX, no CPU service required
    0xc001  // irq 1              foreground bookkeeping may happen later
};
static const pio_program_t control = {handoff, 10, -1};
_Static_assert(PADS_BANK0_GPIO0_DRIVE_BITS == 0x30, "PIO must clear only DRIVE");
_Static_assert(GPIO_DRIVE_STRENGTH_2MA == 0, "cleared DRIVE is the receive bias");

enum { PAD, TIME, READY, CHANNELS };
static unsigned gate, entry, ids[CHANNELS], channel_mask;
static volatile uint32_t boundary, ready_bit = 1u << 5;

static void prepare(unsigned i, const volatile void *src, volatile void *dst, unsigned dreq) {
    unsigned next = ids[i == READY ? READY : i + 1];
    dma_channel_hw_t *ch = &dma_hw->ch[ids[i]];
    // AL1_CTRL writes configuration without triggering a transfer. Only
    // PAD is started by the foreground. READY chains to itself (disabled).
    ch->al1_ctrl = DMA_CH0_CTRL_TRIG_EN_BITS | DMA_CH0_CTRL_TRIG_IRQ_QUIET_BITS |
        DMA_CH0_CTRL_TRIG_HIGH_PRIORITY_BITS |
        (DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD << DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB) |
        (dreq << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB) | (next << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB);
    ch->read_addr = (uintptr_t)src;
    ch->write_addr = (uintptr_t)dst;
    ch->transfer_count = 1;
}

static void configure(void) {
    const unsigned always = DMA_CH0_CTRL_TRIG_TREQ_SEL_VALUE_PERMANENT;
    // No GPIO read-modify-write and no time-based guess about bus latency.
    // First transfer clears the pad's two drive bits through its CLR alias.
    prepare(PAD, &pio0->rxf[gate], hw_clear_alias(&padsbank0_hw->io[SOFT_SERIAL_PIN]),
            pio_get_dreq(pio0, gate, false));
    prepare(TIME, (const volatile void *)0x40054028u, &boundary, always);
    prepare(READY, &ready_bit, &pio0->irq_force, always);
}

bool turn_init(unsigned pin) {
    const rp_dma_channel_t *owned[CHANNELS];
    for (unsigned i = 0; i < CHANNELS; ++i) {
        owned[i] = dmaChannelAlloc(RP_DMA_CHANNEL_ID_ANY, CORTEX_MAX_KERNEL_PRIORITY, NULL, NULL);
        if (!owned[i]) {
            while (i) dmaChannelFree(owned[--i]);
            return false;
        }
        ids[i] = owned[i]->chnidx;
        channel_mask |= owned[i]->chnmask;
    }
    gate = pio_claim_unused_sm(pio0, true);
    entry = pio_add_program(pio0, &control);
    pio_sm_config g = pio_get_default_sm_config();
    sm_config_set_wrap(&g, entry, entry + 9);
    sm_config_set_in_shift(&g, false, false, 32);
    sm_config_set_set_pins(&g, pin, 1);
    pio_sm_init(pio0, gate, entry, &g);
    configure();
    pio_sm_set_enabled(pio0, gate, true);
    return true;
}

// Only used on the existing transmission timeout. The UARTs have stopped.
// Do not let an old DMA token enable RX or change bias in the next frame.
void turn_cancel(void) {
    pio_sm_set_enabled(pio0, gate, false);
    for (unsigned i = 0; i < CHANNELS; ++i)
        dma_hw->ch[ids[i]].al1_ctrl = 0;
    dma_hw->abort = channel_mask;
}

// RP2040 abort may complete before a final write retires. Never wait in
// the keyboard loop. Stay at receive strength and retry before the next TX.
bool turn_recover(void) {
    if (dma_hw->abort & channel_mask) return false;
    for (unsigned i = 0; i < CHANNELS; ++i)
        if (dma_hw->ch[ids[i]].al1_ctrl & DMA_CH0_CTRL_TRIG_BUSY_BITS) return false;
    for (unsigned i = 0; i < CHANNELS; ++i)
        dma_hw->ch[ids[i]].al1_ctrl = DMA_CH0_CTRL_TRIG_READ_ERROR_BITS | DMA_CH0_CTRL_TRIG_WRITE_ERROR_BITS;
    dma_hw->intr = channel_mask;
    pio_sm_clear_fifos(pio0, gate);
    pio_sm_restart(pio0, gate);
    pio_sm_exec(pio0, gate, pio_encode_jmp(entry));
    pio0->irq = (1u << 4) | (1u << 5) | (1u << 6);
    dma_debug_hw->ch[ids[PAD]].ctrdeq = 0;
    configure();
    pio_sm_set_enabled(pio0, gate, true);
    return true;
}

void turn_arm(void) { dma_hw->multi_channel_trigger = 1u << ids[PAD]; }
uint32_t turn_boundary(void) { return acquire(&boundary); }
