// SPDX-License-Identifier: GPL-2.0-or-later
#include "split/wire.h"
#include "board/profile.h"
#include <string.h>

uint8_t wire_size(uint8_t kind) {
    switch (kind & KIND) {
        case OPTIONS: return 6+sizeof(options_t);
        case POLL: case EMPTY: return 6;
        case TIMED: case CHANGE: case SYNC: case SETTINGS: return 11;
        case QUERY: return 9;
        case DATA: return 33;
        default: return 0;
    }
}
static uint16_t checksum(const uint8_t *p, unsigned len) {
    uint16_t crc = 0xffff;
    while (len--) {
        crc ^= *p++ << 8;
        for (unsigned i = 0; i < 8; i++)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
    }
    return crc;
}
void seal(frame_t *f, uint8_t op, uint8_t tag, uint8_t seq) {
    f->b[0] = 0xa7;
    f->b[1] = op | (k_left() ? LEFT_HAND : 0);
    f->b[2] = tag;
    f->b[3] = seq;
    f->n = wire_size(op);
    uint16_t crc = checksum(f->b, f->n - 2);
    memcpy(f->b + f->n - 2, &crc, 2);
}

int parse_byte(frame_t *in, uint8_t b) {
    if (!in->n && b != 0xa7) return -1;
    in->b[in->n++] = b;
    if (in->n < 2) return 0;
    unsigned size = wire_size(in->b[1]);
    if (!size) { in->n = 0; return -1; }
    if (in->n < size) return 0;
    in->n = 0;
    uint16_t crc;
    memcpy(&crc, in->b + size - 2, 2);
    if (checksum(in->b, size - 2) != crc) return -1;
    return !!(in->b[1] & LEFT_HAND) != k_left() ? 1 : -1;
}
