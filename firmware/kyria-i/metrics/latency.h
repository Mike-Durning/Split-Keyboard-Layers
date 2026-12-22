// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/profile.h"
// Field order is shared with the V4 recorder. Each trace = three pages.
enum trace_id {
    RawDown, RawUp, LocalTakeDown, LocalTakeUp, LocalPutDown, LocalPutUp,
    RxTakeDown, RxTakeUp, RxPutDown, RxPutUp, ProcessDown, ProcessUp,
    WaitDown, WaitUp, LocalDoneDown, LocalDoneUp, RxDoneDown, RxDoneUp,
    QueueToDone, RoundTrip, EmptyRoundTrip, ChangeRoundTrip, ParseLag,
    Turnaround, DirectionWork, ComboWork, OverrideWork, TimerWork, QmkWork,
    OtherRoundTrip, TRACE_COUNT
};
#define LIMITS 0,1,2,4,8,12,16,24,32,48,64,96,128,160,200,250,320,400,500,625,750,875,1000,1250,1500,2000,3000,5000,10000
typedef struct {uint32_t count,sum,peak; uint16_t bins[30];} distribution_t;
_Static_assert(sizeof(distribution_t)==72 && TRACE_COUNT<=32,"v4 pages");
void trace_value(enum trace_id id,uint32_t elapsed);
void trace_link(uint32_t elapsed,bool poll,bool change,bool empty,uint32_t lag);
void trace_turn(uint32_t elapsed);
uint32_t trace_start(void);
void trace_finish(enum trace_id id,uint32_t start);
void trace_drain(void);
void trace_usb_arm(unsigned ep,uint32_t origin,bool remote,unsigned edge,uint32_t taken,uint32_t transit);
void trace_usb_clear(void);
