// SPDX-License-Identifier: GPL-2.0-or-later
// Virtual peripheral boundary. The matrix adapter, link and HID are production C.
#include "tests/key.h"
#include "gaming/controller.h"
#include "scan/scan.h"
#include "split/wire.h"
#include "metrics/metrics.h"
#include <assert.h>
#include <string.h>
static uint32_t tick, arrival, speed, spin, queued,tx_end;
static bool left,primary,lit=true;
static frame_t rx,tx;
static uint8_t rd;
uint32_t k_now(void){return tick;}
bool is_keyboard_master(void){return primary;}
bool is_keyboard_left(void){return left;}
bool is_oled_on(void){return lit;}
uint32_t boot_state(void){return 0;}
void scan_enable(void){}
static unsigned suspended;
void screen_suspend(void){suspended++;}
void sleep_tick(uint32_t time){tick=time;k_suspend_tick();}
unsigned sleep_count(void){return suspended;}
uint32_t line_tx_end(void){return tx_end;}
void line_init(void){}
bool line_automatic(void){return true;}
void line_snapshot(uint8_t *dst){memset(dst,0,24);dst[0]=42;}
bool line_idle(void){return true;}
void line_speed(unsigned i){speed=i;}
bool line_fault(void){return false;}
void line_abort(void){}
void line_send(const frame_t *f){assert(!tx.n);tx=*f;tx_end=tick;}
bool line_read(uint8_t *v,uint32_t *at){
    if(rd>=rx.n)return false;
    *v=rx.b[rd++];*at=arrival;return true;
}
bool encoder_dequeue_event(uint8_t *id,bool *cw){
    if(!spin)return false;
    *id=!left;*cw=spin==2;spin=0;return true;
}
bool encoder_queue_event(uint8_t id,bool cw){
    assert(id==left);queued+=cw?1:100;return true;
}
void initialize(int hand,int role,uint32_t time){
    left=hand;primary=role;tick=time;matrix_init();keyboard_post_init_user();
}
void inject(uint32_t state){uint32_t d=0;assert(post_transition(&keys,state,tick,&d));}
void rotate(unsigned dir){spin=dir;}
void illuminate(int on){lit=on;}
unsigned rotations(void){return queued;}
unsigned baud(void){return speed;}
unsigned counter(unsigned i){assert(i<FIELDS);return counters.v[i];}
void step(uint32_t now) {
    static uint8_t prior[8];
    tick=now;
    if(game_active()) game_pass(prior,true);
    else if(matrix_scan() && primary) k_report(true);
    k_end();
}
void receive(uint8_t *p,unsigned n,uint32_t at){
    assert(n<=MAX_PACKET && rd==rx.n);memcpy(rx.b,p,n);rx.n=n;rd=0;arrival=at;
}
unsigned transfer(uint8_t *p){unsigned n=tx.n;memcpy(p,tx.b,n);tx.n=0;return n;}
void window(uint32_t id){
    scan_window_t *w=scan_current();
    w->start=id*1000000u;
    w->span=1000000;w->n=8000;w->hist[125]=8000;w->max=w->ordinary=125;
    scan_commit();
}
int hid(uint8_t *p){raw_hid_receive_kb(p,32);return p[3];}
static const controller_map_t *chosen=&installed[0];
const controller_map_t *controller_current(void){return chosen;}
void controller_select(const controller_map_t *next){chosen=next;}
bool controller_leave(void){return true;}
bool controller_ready(void){return true;}
void controller_service(void){}
void controller_batch(uint32_t left,uint32_t right,bool priority){(void)priority;(void)left;(void)right;
    k_usb_prepare(2);k_usb_post(2);k_usb_launch(2);k_report(true);k_usb_complete(2);}
bool gaming_idle(void){return true;}
void gaming_suspend(void){}
unsigned tag(void){return options_tag();}
