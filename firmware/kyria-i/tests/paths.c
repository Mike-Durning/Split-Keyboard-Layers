// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "split/anchor.h"
#include "gaming/controller.h"
#include "metrics/history.h"

enum { USB_ACTIVE=4, MSG_OK=0, TIME_IMMEDIATE=0, REPORT_ID_JOYSTICK=7 };
typedef struct {
    bool suspended, full;
    uint8_t *ptr, out[9];
} output_buffers_queue_t;
typedef struct {output_buffers_queue_t obqueue;struct {int usbp;} config;} usb_endpoint_in_t;
static unsigned locked,posts;
static void osalSysLock(void) {assert(!locked);locked++;}
static void osalSysUnlock(void) {assert(locked);locked--;}
static int usbGetDriverStateI(int n) {assert(locked);return n;}
static bool obqIsFullI(output_buffers_queue_t *q){assert(locked);return q->full;}
static int obqGetEmptyBufferTimeoutS(output_buffers_queue_t *q,int wait){
    assert(locked && !wait && !q->ptr && !q->suspended && !q->full);
    q->ptr=q->out;
    return MSG_OK;
}
static void obqPostFullBufferS(output_buffers_queue_t *q,unsigned n){
    assert(locked && q->ptr==q->out && n==9);
    q->ptr=NULL;q->full=true;posts++;
}
#include "gaming/post.h"
static void posting(void) {
    usb_endpoint_in_t ep={0};
    pad_state_t s={-127,127,47,0,-1,127,82,9};
    uint8_t expect[]={7,129,127,47,0,255,127,82,9};
    assert(!game_post(&ep,&s));
    ep.config.usbp=USB_ACTIVE;
    ep.obqueue.suspended=true;
    assert(!game_post(&ep,&s));
    ep.obqueue.suspended=false;
    ep.obqueue.ptr=ep.obqueue.out+4;
    assert(!game_post(&ep,&s) && ep.obqueue.ptr==ep.obqueue.out+4);
    ep.obqueue.ptr=NULL;
    assert(game_post(&ep,&s));
    s.x=127;
    assert(!game_post(&ep,&s) && !memcmp(ep.obqueue.out,expect,9));
    ep.obqueue.full=false;
    assert(game_post(&ep,&s) && ep.obqueue.out[1]==127 && posts==2 && !locked);
}
static void anchors(void) {
    uint8_t wire[5];
    uint32_t peer=17,tx=UINT32_MAX-99,state;
    for(int i=-4096;i<28672;i++) {
        uint32_t mask=(uint32_t)i*1919231u & VALID_KEYS;
        assert(anchor_encode(wire,mask,peer,peer-i));
        uint32_t t=anchor_decode(wire,&state,tx,tx+200);
        assert(mask==state);
        assert(t==(i< -200?NO_TRANSIT:(uint32_t)(200+i)));
    }
    assert(!anchor_encode(wire,2,peer,peer+4097));
    assert(!anchor_encode(wire,2,peer,peer-28672));
    assert(!anchor_encode(wire,1,0,0));
    assert(anchor_encode(wire,VALID_KEYS,4,UINT32_MAX-7));
    assert(anchor_decode(wire,&state,31,5000)==NO_TRANSIT);
}
static void history(void) {
    uint8_t bytes[24];
    for(unsigned i=1;i<70000;i++){
        bool game=(i/79)%2;
        assert(counters.v[0]==0 && counters.dist[29].bins[29]==0);
        counters.v[0]=i;
        counters.dist[29].bins[29]=7;
        history_commit(game);
        unsigned passes=1;
        while(!history_ready())passes++;
        assert(passes==(game?39:1));
        uint16_t id=0;
        assert(history_page(&id,0,true,bytes) && id==(uint16_t)i);
        unsigned value;
        memcpy(&value,bytes,4);
        assert(value==i);
        if(i>=64){
            id=i-63;
            assert(history_page(&id,0,false,bytes));
            memcpy(&value,bytes,4);
            assert(value==i-63);
            id=i-64;
            assert(!history_page(&id,0,false,bytes));
        }
    }
}
int main(void){
    anchors(); posting(); history();
    puts("All signed split offsets, independent wraps, queue busy, suspended, partial, exact nine bytes and 69,999 mixed history commits passed");
    return 0;
}
