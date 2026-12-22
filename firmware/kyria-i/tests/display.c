// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise the actual display service with a synthetic QMK renderer and bus.
#include "tests/key.h"
#include "display/bus.h"
#include "metrics/metrics.h"
#include "gaming/controller.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define OLED_BLOCK_TYPE uint32_t
#define OLED_ROTATION_0 0
#define MIN(a,b) ((a)<(b)?(a):(b))

static record_t sample;
record_t *metrics_live=&sample;
uint32_t oled_dirty;
static uint32_t now;
static unsigned stock, labels, clears, resets, layer_state, default_layer_state;
static bool primary=true,game,on=true;
static enum bus_event pending;
static uint8_t mode;
typedef struct { uint8_t raw; } leds_t;
static leds_t leds;

uint32_t k_now(void){return now;}
uint8_t mode_get(void){return mode;}
bool k_left(void){return true;}
bool k_primary(void){return primary;}
bool game_active(void){return game;}
const controller_map_t *controller_current(void){return &installed[0];}
bool link_lit(void){return true;}
bool link_connected(void){return true;}
bool input_waiting(void){return false;}
bool bus_room(void){return true;}
bool bus_flush(void){return pending==IDLE;}
enum bus_event bus_step(uint32_t t){(void)t;enum bus_event e=pending;pending=IDLE;return e;}
void metrics_display(uint32_t *hz,uint32_t *peak,uint32_t *misses){*hz=*peak=*misses=0;}
bool is_oled_on(void){return on;}
static void oled_on(void){on=true;}
static void oled_off(void){on=false;}
static void oled_clear(void){clears++;}
static void oled_init(int r){(void)r;resets++;}
static uint32_t get_highest_layer(uint32_t x){return x;}
static leds_t host_keyboard_led_state(void){return leds;}
static const char *get_u16_str(uint32_t v,char p){(void)v;(void)p;return "";}
static void oled_write(const char *s,bool invert){(void)s;(void)invert;}
static void oled_write_ln(const char *s,bool invert){
    assert(!invert);
    if(!strcmp(s,"Melee")) labels++;
    else assert(!strcmp(s,"Gaming Controller"));
}
bool oled_task_user(void);
static void oled_task(void){if(oled_task_user())stock++;}
#include "display/screen.c"

static void advance(unsigned us){now+=us;screen_service(false);}
int main(void) {
    advance(1);assert(stock==1);
    advance(50001);assert(stock==1);
    leds.raw=2;advance(50001);assert(stock==2);
    layer_state=2;advance(50001);assert(stock==3);
    game=true;advance(1);assert(labels==1 && clears==1);
    advance(50001);assert(labels==1);
    pending=FAULT;advance(1);advance(250001);advance(50001);
    assert(resets==1 && labels==2);
    screen_suspend();assert(!on);
    advance(50001);screen_service(true);assert(on);
    game=false;advance(1);assert(stock==4);
    primary=false;game=true;advance(50001);advance(50001);
    assert(stock==5 && labels==2);
    mode=SCREEN_OFF;advance(1);assert(!on);
    puts("Primary game label, cached secondary logo, layer and lock refresh, exit, fault, sleep and wake passed");
}
