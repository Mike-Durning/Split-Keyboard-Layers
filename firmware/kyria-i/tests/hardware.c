// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise the production row scanner and I2C pump with a fake register file.
#include "scan/scan.h"
#include "metrics/metrics.h"
#include "display/bus.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {uint32_t gpio_in,gpio_oe_set,gpio_oe_clr,gpio_clr;} pins_t;
static volatile pins_t pins;
#define sio_hw (&pins)
#define GPIO_FUNC_SIO 5
static record_t standalone;
record_t *metrics_live=&standalone;
static uint32_t now, origin, selected, mode, seen, masks, pauses;
static bool left,scanning;
static jmp_buf stop;
static unsigned raw_reads,cleared,clear_count;
static const unsigned rows[2][4]={{27,26,22,20},{4,5,6,7}};
static void gpio_set_function(unsigned p,unsigned f){assert(f==5);masks|=1u<<p;}
static void gpio_pull_up(unsigned p){assert((masks>>p)&1);}
bool k_left(void){return left;}
uint8_t mode_get(void){return mode;}
bool scan_checkpoint(void){
    if(!pauses && now-origin>400000) {
        assert(!selected);now+=21000;pauses++;return true;
    }
    return false;
}
uint32_t k_now(void){
    if(!scanning)return now;
    if(pins.gpio_oe_set) {
        assert(!selected);
        if(raw_reads) {assert(now-cleared>=settling(mode));clear_count++;}
        selected=pins.gpio_oe_set; pins.gpio_oe_set=0;
        assert(selected==(1u<<rows[left][raw_reads%4]));
        pins.gpio_in=~0u;
        if(now-origin>50000 && now-origin<70000 && raw_reads%4==0)
            pins.gpio_in&=~(1u<<(left?27:4)); // row 0 col 1
        raw_reads++;
    }
    if(pins.gpio_oe_clr) {
        if(selected) assert(selected==pins.gpio_oe_clr);
        cleared=now;
        selected=0; pins.gpio_oe_clr=0;
    }
    if(now-origin>=1100000)longjmp(stop,1);
    return now++;
}
#include "scan/scanner.c"

typedef struct {uint32_t enable,intr_mask,con,fs_scl_hcnt,fs_scl_lcnt,fs_spklen,sda_hold,
    tar,raw_intr_stat,clr_intr,clr_stop_det,txflr,data_cmd;} i2c_hw_t;
static i2c_hw_t bus;
static struct {uint32_t reset,reset_done;} resets;
#define i2c1_hw (&bus)
#define resets_hw (&resets)
enum { RESETS_RESET_I2C1_BITS=1, I2C_IC_CON_MASTER_MODE_BITS=1,I2C_IC_CON_IC_SLAVE_DISABLE_BITS=64,
    I2C_IC_CON_IC_RESTART_EN_BITS=32,I2C_IC_CON_TX_EMPTY_CTRL_BITS=256,I2C_IC_CON_SPEED_VALUE_FAST=2,
    I2C_IC_CON_SPEED_LSB=1,I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS=64,I2C_IC_RAW_INTR_STAT_TX_OVER_BITS=8,
    I2C_IC_RAW_INTR_STAT_STOP_DET_BITS=512,I2C_IC_DATA_CMD_STOP_BITS=512 };
#define clock_get_hz(x) 125000000u
#define palSetLineMode(p,m) ((void)0)
static void reset_block(uint32_t m){memset(&bus,0,sizeof bus);resets.reset=m;}
static void hw_clear_bits(uint32_t *p,uint32_t m){*p &= ~m;}
#include "display/i2c.c"
static void display_tests(void) {
    now=UINT32_MAX-10;
    oled_driver_init();
    assert(bus_step(now+3)==BUSY && bus_step(now+4100)==EXPIRED);
    resets.reset_done=1;
    bus_restart();
    uint8_t data[32];memset(data,0x55,32);
    assert(oled_send_data(data,32));data[31]=0;
    assert(bus_step(now)==BUSY && bus.tar==0x3c && offset==12);
    assert(bus_step(now+200)==BUSY && offset==24);
    assert(bus_step(now+500)==BUSY && bus.data_cmd==0x255);
    bus.raw_intr_stat=512;assert(bus_step(now+800)==COMPLETE && bus_flush());
    bus.raw_intr_stat=0;
    assert(oled_send_cmd(data,2));assert(bus_step(now)==BUSY);
    assert(bus_step(now+4001)==EXPIRED);
    bus_restart();assert(oled_send_data(data,32));
    bus.raw_intr_stat=64;assert(bus_step(now)==FAULT);
    bus_restart();
    for(int i=0;i<8;i++)assert(oled_send_cmd(data,2));
    assert(!bus_room() && !oled_send_cmd(data,2) && bus_step(now)==FAULT);
    bus_restart();assert(bus_step(now)==IDLE && bus_room());
}
int main(int argc, char **argv) {
    assert(argc==3 || argc==4);
    left=atoi(argv[1]);mode=atoi(argv[2]);origin=now=UINT32_MAX-30000;
    if(argc==4) options_apply(&(options_t){.flags=CONTROLLER_PAD|DETAIL,.press=5,.release=5});
    scanning=true;
    if(!setjmp(stop)) {scan_enable();scan_run(left);}
    scanning=false;
    assert(clear_count>10000 && !!filter.policy.game==(argc==4));
    assert(__builtin_popcount(masks)==11 && !(masks&1));
    transition_t event;
    assert(next_transition(&keys,&event,&seen) && event.state==2);
    assert(next_transition(&keys,&event,&seen) && !event.state);
    assert(!next_transition(&keys,&event,&seen) && !seen);
    const scan_window_t *w=scan_ready();
    assert(w && w->gaps==1 && w->max>20000 && w->skipped>150 && w->ordinary<=250);
    assert(w->n>3000 && w->n<8000 && w->sat==1);
    assert((mode==1)==(w->late>0));
    if(left && !mode)display_tests();
    printf("Mock timer and SIO: %s %u us, wrap, deliberate pause and edge stream passed\n",left?"left":"right",settling(mode));
    return 0;
}
