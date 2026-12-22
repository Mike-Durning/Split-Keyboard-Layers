// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/profile.h"

// Primary foreground transaction. Only retries of a pending request may
// complete it. A rejected switch retains the previous controller.
enum selection_result { SELECT_REJECTED, SELECT_PENDING, SELECT_APPLIED };
enum selection_result selection_request(uint16_t game,uint8_t mode,const options_t *profile);
