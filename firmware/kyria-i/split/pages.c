// SPDX-License-Identifier: GPL-2.0-or-later
#include "split/reliable.h"
#include "metrics/metrics.h"
#include "metrics/event.h"
#include <string.h>

// One outstanding page, read only after a capture. The caller polls for the
// matching reply. No synchronous wait on the keyboard or raw HID path.
static query_t requested, result;
static int status;
static uint32_t expires;
void cancel_query(void) { status=NO_ANSWER; }

int link_page(query_t *q) {
    if (due(k_now(), expires)) status = NO_ANSWER;
    if (status && requested.page == q->page && requested.id == q->id) {
        if (status == READY) {
            *q = result;
            status = NO_ANSWER;
            return READY;
        }
        return NOT_READY;
    }
    requested = *q;
    expires = k_now() + 150000;
    status = NOT_READY;
    return NOT_READY;
}
bool need_query(void) {
    if (due(k_now(), expires)) status = NO_ANSWER;
    return status == NOT_READY;
}
void request_query(frame_t *out) {
    out->b[4] = requested.page;
    memcpy(out->b + 5, &requested.id, 2);
}
void reply_query(frame_t *out, const frame_t *in) {
    uint16_t id;
    memcpy(&id, in->b + 5, 2);
    uint8_t p = in->b[4];
    bool ok=(p==CAPABILITY_PAGE && id==CAPABILITY_ID)
        ? link_automatic() && event_read(0,0,out->b+7)
        : history_page(&id,p & 127,p & NEWEST,out->b+7);
    out->b[4] = ok ? (p & 127) : 255;
    memcpy(out->b + 5, &id, 2);
}
void receive_query(const frame_t *in) {
    if (!need_query()) return;
    memcpy(&result.id, in->b + 5, 2);
    result.page = in->b[4];
    if (result.page != 255 && ((requested.page & 127) != result.page ||
        (!(requested.page & NEWEST) && requested.id != result.id))) return;
    memcpy(result.data, in->b + 7, 24);
    status = READY;
}
