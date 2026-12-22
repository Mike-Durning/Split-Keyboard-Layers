// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sched.h>
#include "metrics/metrics.h"
#include "scan/scan.h"
#include "split/reliable.h"
#include "display/bus.h"

static uint32_t now, running, steps;
static bool advance;
uint32_t k_now(void) { if (advance) ++now; return now; }
bool k_primary(void) { return true; }
bool k_left(void) { return false; }
static void check_matrix(void) {
    const uint8_t gpio[][7]={{23,4,5,6,7,8,21},{8,27,26,22,20,23,21}};
    for (unsigned left=0; left<2; left++)
        for (int keys_on=0;keys_on<128;keys_on++) {
            uint32_t sample=0;
            for(int i=0;i<7;i++) if (keys_on & (1<<i)) sample |= 1u << gpio[left][i];
            assert(columns(sample,left)==keys_on);
        }
    assert(__builtin_popcount(VALID_KEYS)==25);
    filter_t f={0};
    uint32_t t=UINT32_MAX-1000;
    assert(qualify(&f,6,t,0)==6);
    assert(qualify(&f,0,t+200,0)==6);
    assert(qualify(&f,2,t+5000,0)==6);
    assert(qualify(&f,6,t+9999,0)==6);
    assert(qualify(&f,2,t+10000,0)==6);
    assert(qualify(&f,2,t+14999,0)==6);
    assert(qualify(&f,2,t+15000,0)==2);
    assert(qualify(&f,6,t+15001,0)==6);
    memset(&f,0,sizeof f);
    assert(!qualify(&f,8,t,1));
    assert(!qualify(&f,0,t+4000,1));
    assert(!qualify(&f,8,t+6000,1));
    assert(qualify(&f,8,t+11000,1)==8);
    assert(qualify(&f,0,t+12000,1)==8);
    assert(!qualify(&f,0,t+17000,1));
    uint32_t miss=0;
    assert(next_start(t,t+85,&miss)==t+125 && !miss);
    assert(next_start(t,t+1020,&miss)==t+1125 && miss==8);
    for (unsigned i=0;i<4;i++) assert(settling(i)==((unsigned[]){20,30,10,5})[i]);
    puts("Both column maps (256 patterns), valid mask, simultaneous edges, chatter, lockout, deferred fallback and timer wrap passed");
}
static void check_queue(void) {
    channel_t c={0};
    c.head=c.tail=c.seen=c.sent=UINT32_MAX-4;
    c.latest.seq=c.seen;
    uint32_t depth=0,lost=0;
    transition_t t;
    for(unsigned i=0;i<CAPACITY;i++) assert(post_transition(&c,i&1?0:6,i,&depth));
    assert(!post_transition(&c,4,500,&depth));
    assert(!post_transition(&c,0,600,&depth));
    assert(depth==CAPACITY);
    for(unsigned i=0;i<CAPACITY;i++) {
        assert(next_transition(&c,&t,&lost));
        assert(t.state==(i&1?0:6) && t.when==i);
    }
    assert(next_transition(&c,&t,&lost) && lost==1 && t.state==0);
    assert(!next_transition(&c,&t,&lost));
    outbox_t o={0}; inbox_t in={0}; update_t u={0}; uint8_t id,enc;
    for(unsigned i=1;i<=600;i++) {
        assert(enqueue(&o,(update_t){i&1?2:0,i%3,0}));
        assert(prepare_update(&o,&u,&id) && id==(uint8_t)i);
        assert(accept_update(&in,u,id,true,now));
        assert(get_update(&in,&t,&enc) && enc==i%3);
        assert(accept_update(&in,u,id,true,now) && !get_update(&in,&t,&enc));
        confirm(&o,id-1); assert(pending(&o)==1);
        confirm(&o,id); assert(!pending(&o));
    }
    assert(!accept_update(&in,u,id+2,true,now));
    release_peer(&in,now); assert(get_update(&in,&t,&enc) && t.state==0);
    assert(accept_update(&in,(update_t){4,0,0},22,false,now) && get_update(&in,&t,&enc));
    puts("FIFO capacity, repair after overflow, event and index wrap, 600 ACKs, replay suppression, gaps, encoder and resync passed");
}

static void *worker(void *p) {
    (void)p;
    publish(&running,1);
    while(acquire(&running)) {
        scan_checkpoint();
        publish(&steps,steps+1);
    }
    return NULL;
}
static void check_flash(void) {
    assert(scanner_park()); scanner_resume();
    scanner_start(true);
    advance=true; now=UINT32_MAX-100;
    assert(!scanner_park()); // no worker, fail closed
    advance=false;
    pthread_t th;
    assert(!pthread_create(&th,NULL,worker,NULL));
    while(!acquire(&running)) sched_yield();
    for(int i=0;i<1000;i++) {
        assert(scanner_park());
        uint32_t s=acquire(&steps);
        sched_yield();
        assert(s==acquire(&steps));
        now+=27;
        scanner_resume();
    }
    publish(&running,0);
    assert(!pthread_join(th,NULL));
    assert(counters.v[FlashN]==1000 && counters.v[Flash_us]==27000);
    printf("1000 threaded SRAM park/resume handshakes, prelaunch bypass and missing acknowledgment passed (host simulation)\n");
}
int main(void) {
    check_matrix(); check_queue(); check_flash();
    recovery_t r={0}; now=UINT32_MAX-50;
    assert(!retry_display(&r,now,EXPIRED) && r.waiting);
    assert(!retry_display(&r,now+249999,IDLE));
    assert(retry_display(&r,now+250000,IDLE) && !r.waiting);
    assert(!retry_display(&r,100,FAULT));
    assert(retry_display(&r,250100,IDLE));
    scan_window_t w={.n=8000,.hist={[125]=7600,[126]=320,[190]=71},.sat=9};
    assert(percentile(&w,500)==125 && percentile(&w,950)==125);
    assert(percentile(&w,990)==126 && percentile(&w,999)==256);
    puts("OLED timeout and fault backoff with wrap, nearest-rank quantiles and overflow bin passed");
    return 0;
}
