// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#define IS_UNDERGLOW_KEYCODE(x) ((x)>=0x7820 && (x)<=0x782a)
#define IS_RGB_KEYCODE(x) ((x)>=0x782b && (x)<=0x7834)
#define IS_RGB_MATRIX_KEYCODE(x) ((x)>=0x7840 && (x)<=0x784c)
#define dynamic_keymap_get_keycode(l,r,c) ((l)==6 && (r)==2 ? 0x7820 : 0)
#define dynamic_keymap_get_encoder(l,i,d) 0
