// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/contract.h"
enum {
    MATRIX_ROWS=8, MATRIX_COLS=7, NUM_ENCODERS=2, SPLIT_HAND_PIN=9, USB_VBUS_PIN=19,
    DIODE_DIRECTION=0, COL2ROW=0, DYNAMIC_KEYMAP_LAYER_COUNT=8, ENCODER_RESOLUTION=2
};
bool is_keyboard_master(void);
bool is_keyboard_left(void);
bool is_oled_on(void);
bool encoder_dequeue_event(uint8_t *idx,bool *cw);
bool encoder_queue_event(uint8_t idx,bool cw);
void matrix_init_user(void);
void matrix_scan_user(void);
void matrix_slave_scan_user(void);
void matrix_init(void);
uint8_t matrix_scan(void);
uint8_t matrix_get_row(uint8_t row);
void keyboard_post_init_user(void);
void raw_hid_receive_kb(uint8_t *d,uint8_t n);
typedef struct { uint8_t col,row; } keypos_t;
uint8_t layer_switch_get_layer(keypos_t);
uint16_t keymap_key_to_keycode(uint8_t,keypos_t);
uint8_t has_anykey(void);
uint8_t has_anymod(void);
void send_keyboard_report(void);
