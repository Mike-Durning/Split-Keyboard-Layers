// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "metrics/latency.h"
// Do not add key positions, codes or text to these counters. Six u32 per HID page.
enum field {
    ScanN, ScanSpan_us, P50_us, P95_us, P99_us, P999_us,
    ScanMax_us, NormalMax_us, Missed, Saturated, ScanWork_us, ScanWorkMax_us,
    Depth, Overflow, Lost, Consumed, ConsumeSum_us, ConsumeMax_us,
    LoopN, LoopSpan_us, LoopMax_us, Reports, ReportSum_us, ReportMax_us,
    RemoteRx, RxAgeSum_us, RxAgeMax_us, RemoteReports, RxReportSum_us, RxReportMax_us,
    Polls, RttN, RttSum_us, RttMax_us, Retries, Errors,
    Timeouts, Recoveries, Disconnects, LinkTx, Replays, LinkLost,
    OledCalls, OledWork_us, OledMax_us, Transfers, OledErrors, OledTimeouts,
    OledRetries, FlashN, Flash_us, FlashMax_us, FlashGaps, FlashMissed,
    Mode, Baud, StaleLighting, SkippedWindows, UsbFailed, LinkDepth,
    Duplicates, Repairs, Linked, ConfigChanges, LoopNormalMax_us, ScanStart_us,
    OptionsTag, OptionsFlags, PressPolicy, ReleasePolicy, OverrideN, TraceMask,
    LocalDown, LocalUp, LocalMixed, RemoteDown, RemoteUp, RemoteMixed,
    NoSync, CompletionLost, TraceOverflow, DirectionChanges, Reversals, TieBatches,
    FIELDS
};
enum { BASE_PAGES = FIELDS / 6, PAGES = BASE_PAGES + TRACE_COUNT*3, HISTORY = 64, BINS = 256 };
typedef struct { uint32_t v[FIELDS]; distribution_t dist[TRACE_COUNT]; } record_t;
typedef struct {
    uint32_t n, start, span, max, ordinary, late, busy, peak, depth, full, gaps, skipped, sat, trace_overflow;
    uint16_t hist[BINS];
    distribution_t raw[2];
} scan_window_t;
extern record_t *metrics_live;
#define counters (*metrics_live)
#define INC(f) (++counters.v[f])
static inline void maximum(uint32_t *p, uint32_t x) { if (*p < x) *p = x; }
static inline void measure(enum field count, uint32_t d) {
    counters.v[count]++;
    counters.v[count+1] += d;
    maximum(&counters.v[count+2], d);
}
void metrics_tick(uint32_t now, bool linked, uint32_t obsolete);
bool history_page(uint16_t *id, uint8_t page, bool newest, uint8_t *bytes);
void metrics_display(uint32_t *hz, uint32_t *peak, uint32_t *misses);
void k_begin(bool remote, uint32_t timestamp, uint32_t old, uint32_t state);
void k_relay(uint32_t elapsed,uint32_t old,uint32_t state);
void raw_sample(scan_window_t *w,bool down,uint32_t elapsed);
void k_end(void);
void metrics_flash(uint32_t duration);
uint32_t percentile(const scan_window_t *w, unsigned permille);
scan_window_t *scan_current(void);
void scan_commit(void);
const scan_window_t *scan_ready(void);
void scan_release(void);
uint32_t scan_skips(void);
