// SPDX-License-Identifier: GPL-2.0-or-later
#include "split/reliable.h"
#include "metrics/metrics.h"
#include "split/anchor.h"
#include <string.h>
#include "split/offer.h"
static offer_t trial;
static bool offered_packet, quarantine_sync;
static uint32_t quarantined;
static uint32_t confirmed_profile, sent_profile;
static bool refresh_profile, boot_upgrade;

enum { GUARD = 32, RESYNC_US = 16000, DROP_US = 50000, TIMEOUT_US = 3400 };
static frame_t input, response;
static outbox_t out;
static inbox_t in;
static uint32_t mirror, last_good, last_byte, last_sync, next_poll, sent, tx_at;
static uint8_t ticket, request, proposed, speed, failures;
static bool waiting, replying, online, power_on, resync, initialized;
static uint32_t sent_state, transit;
static bool want_anchor;
static uint8_t sent_options;

void link_init(void) {
    line_init();
    boot_upgrade = k_primary();
    resync = true;
    initialized = true;
    next_poll = k_now() + 100;
}
bool link_connected(void) { return online; }
bool link_automatic(void) { return line_automatic(); }
void link_snapshot(uint8_t *dst) { line_snapshot(dst); }
bool link_lit(void) { return !online || power_on; }
uint32_t link_mirror(void) { return mirror; }
bool link_room(void) { return !online || pending(&out) < 64; }
void link_offer(uint32_t state, uint8_t encoder,uint32_t when) {
    if (!online || !enqueue(&out, (update_t){state, encoder, when})) INC(LinkLost);
}
bool link_pending(void) { return in.available; }
void link_quarantine_on_return(void) {
    if(!online) quarantine_sync=true;
}
bool link_get(transition_t *remote, uint8_t *encoder,uint32_t *age) {
    if(!get_update(&in,remote,encoder)) return false;
    if(quarantined) {
        quarantined&=remote->state;
        remote->state&=~quarantined;
    }
    *age=transit;
    return true;
}

// Reuse the CRC-checked request/reply order. A new target never
// becomes visible locally until the caller rechecks idle and commits.
int link_prepare_offer(const options_t *next,uint32_t signature,uint16_t game,uint8_t mode) {
    if(!online || quarantined || quarantine_sync || !link_automatic() || offer_expired(&trial,k_now())) return NO_ANSWER;
    if(trial.active) {
        if(!offer_matches(&trial,next,game,mode)) return NO_ANSWER;
        return trial.accepted ? READY : NOT_READY;
    }
    query_t q={.page=CAPABILITY_PAGE,.id=CAPABILITY_ID};
    if(link_page(&q)!=READY) return NOT_READY;
    if(q.page!=CAPABILITY_PAGE || q.id!=CAPABILITY_ID ||
       memcmp(q.data,&signature,sizeof signature)) return NO_ANSWER;
    trial=(offer_t){.active=true,.settings=*next,.game=game,.mode=mode,
                    .deadline=k_now()+150000};
    return NOT_READY;
}
void link_finish_offer(bool commit) {
    if(!trial.active) return;
    if(commit && trial.accepted) {
        confirmed_profile=options_epoch();
        refresh_profile=false;
    } else refresh_profile=true;
    trial=(offer_t){0};
}

static void change_speed(uint8_t value) {
    if (speed != value) line_speed(value);
    speed = value;
}
static void detach(uint32_t now) {
    if (online) {
        INC(Disconnects);
        if (k_primary()) release_peer(&in, now);
        counters.v[LinkLost] += pending(&out);
        out = (outbox_t){0};
    }
    if(quarantined) quarantine_sync=true;
    link_finish_offer(false);
    cancel_query();
    online = waiting = replying = false;
    resync = refresh_profile = true;
    mirror = 0;
    want_anchor=false;
    transit=NO_TRANSIT;
    boot_upgrade = false; // Recovery stays at base speed until reset or explicit selection.
    proposed = 0;
    change_speed(0);
    mode_apply(mode_get() & ~SPEED_MASK);
    next_poll = now + 5000;
}
static void healthy(uint32_t now) {
    if (!online) INC(Recoveries);
    online = true;
    failures = 0;
    last_good = now;
}

static void send_poll(uint32_t now, uint32_t local, bool lit) {
    frame_t f = {0};
    uint8_t options = mode_get() | (lit ? 128 : 0);
    if(game_active() && detail_on()) local |= WANT_ANCHOR;
    request = POLL;
    if (resync || options != sent_options || local != sent_state || now - last_sync >= RESYNC_US) {
        request = SETTINGS;
        f.b[4] = sent_options = options;
        sent_state = local;
        memcpy(f.b + 5, &local, 4);
        last_sync = now;
    } else if (trial.active && !trial.accepted) {
        request=OPTIONS;
        offered_packet=true;
        memcpy(f.b+4,&trial.settings,sizeof trial.settings);
    } else if (!trial.active && (refresh_profile || confirmed_profile!=options_epoch())) {
        offered_packet=false;
        request=OPTIONS;
        sent_profile=options_epoch();
        memcpy(f.b+4,options_get(),sizeof(options_t));
    } else if (need_query()) {
        request = QUERY;
        request_query(&f);
    }
    seal(&f, request | (in.known ? ACK_OK : 0), ++ticket, in.last);
    sent = tx_at = now;
    waiting = true;
    INC(Polls);
    line_send(&f);
}

static bool primary_rx(uint32_t now) {
    uint8_t op = input.b[1] & KIND;
    if (!waiting || input.b[2] != ticket || op < EMPTY || op>TIMED) return false;
    bool change=op==CHANGE || op==TIMED;
    if (op == DATA) {
        if (request != QUERY) return false;
        receive_query(&input);
    } else if (op != EMPTY) {
        update_t u = {.encoder = input.b[4]};
        uint32_t age=NO_TRANSIT;
        if(op==TIMED) {
            if(!(sent_state&WANT_ANCHOR)) return false;
            u.encoder=0;
            age=anchor_decode(input.b+4,&u.state,line_tx_end(),now);
        } else memcpy(&u.state, input.b + 5, 4);
        if ((u.state & ~VALID_KEYS) || u.encoder > 2 ||
            !accept_update(&in, u, input.b[3], change, now)) return false;
        if(quarantine_sync) {
            quarantined=u.state;
            quarantine_sync=false;
        }
        if(in.available) transit=age;
    }
    if (request == SETTINGS) {
        change_speed((sent_options & SPEED_MASK) >> 5);
        resync = false;
        // Complete an ordinary two-way exchange at the discovery speed
        // before making the usual acknowledged speed change. Only once.
        if (boot_upgrade) {
            boot_upgrade = false;
            if (mode_get() == 0) mode_apply(KYRIA_DEFAULT_MODE);
        }
    }
    if (request==OPTIONS) {
        if(offered_packet) {
            if(trial.active) trial.accepted=true;
        } else {
            confirmed_profile=sent_profile;
            refresh_profile=false;
        }
    }
    measure(RttN, now - sent);
    if(detail_on()) trace_link(now-sent, request==POLL, change, op==EMPTY,
                               k_now()-last_byte);
    waiting = false;
    next_poll = now + GUARD;
    return true;
}

static bool remote_rx(uint32_t now, uint32_t local) {
    uint8_t op = input.b[1] & KIND;
    if (op > QUERY || replying) return false;
    if(op==OPTIONS) {
        options_t profile;
        memcpy(&profile,input.b+4,sizeof profile);
        if(!options_valid(&profile)) return false;
        options_apply(&profile);
    }
    if (op == SETTINGS) {
        if (!valid_mode(input.b[4] & 127)) return false;
        power_on = input.b[4] & 128;
        mode_apply(input.b[4] & 127);
        memcpy(&mirror, input.b + 5, 4);
        want_anchor=!!(mirror&WANT_ANCHOR);
        mirror &= VALID_KEYS;
        proposed = mode_get() >> 5;
    }
    if (input.b[1] & ACK_OK) confirm(&out, input.b[3]);
    update_t u = {.state = local};
    uint8_t id = out.seq, kind = EMPTY;
    response = (frame_t){0};
    if (prepare_update(&out, &u, &id)) kind = CHANGE;
    else if (op == SETTINGS || !online || now - last_sync >= RESYNC_US) {
        kind = SYNC;
        last_sync = now;
    } else if (op == QUERY) {
        kind = DATA;
        reply_query(&response, &input);
    }
    if(kind==CHANGE && !u.encoder && want_anchor && game_active() && detail_on() &&
       anchor_encode(response.b+4,u.state,last_byte,u.when)) kind=TIMED;
    if (kind == CHANGE || kind == SYNC) {
        response.b[4] = u.encoder;
        memcpy(response.b + 5, &u.state, 4);
    }
    seal(&response, kind, input.b[2], id);
    replying = true;
    next_poll = now + GUARD;
    return true;
}

void link_step(uint32_t now, uint32_t local, bool lit) {
    if (!initialized) return;
    bool master = k_primary();
    if(offer_expired(&trial,now)) link_finish_offer(false);
    if (!line_idle()) {
        if (now - tx_at <= TIMEOUT_US) return;
        INC(Timeouts);
        line_abort();
    }
    if (!master && !replying) change_speed(proposed);
    if (line_fault()) { INC(Errors); input.n = 0; }
    if (input.n && due(now, last_byte + 2000)) { INC(Timeouts); input.n = 0; }
    if (online && now - last_good >= DROP_US) detach(now);
    uint8_t byte;
    for (unsigned budget = 0; budget < MAX_PACKET && line_read(&byte, &last_byte); budget++) {
        if (due(now, last_byte + (master ? TIMEOUT_US : 1100))) {
            if (input.n) INC(Timeouts);
            input.n = 0;
            continue;
        }
        int s = parse_byte(&input, byte);
        if (!s) continue;
        if (s < 0 || !(master ? primary_rx(now) : remote_rx(now, local))) INC(Errors);
        else {
            healthy(now);
            next_poll = last_byte + GUARD;
        }
        if (s > 0) break;
    }
    if (waiting && now - sent > TIMEOUT_US) {
        INC(Timeouts);
        waiting = false;
        resync = true;
        if (failures < 3) { failures++; INC(Retries); }
        next_poll = now + (failures < 3 ? 200 : 5000);
    }
    if (!due(now, next_poll)) return;
    if (master && !waiting && !in.available) send_poll(now, local, lit);
    else if (!master && replying) {
        replying = false;
        if (due(now, last_byte + 1100)) { INC(Timeouts); return; }
        if(detail_on()) trace_turn(k_now()-last_byte);
        tx_at = now;
        line_send(&response);
    }
}
