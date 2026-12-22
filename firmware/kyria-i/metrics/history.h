// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "metrics/metrics.h"

// Core 0 owns the active and spare records plus 64 published pointers.
// A retiring slot is no longer readable before the first clearing pass.
bool history_ready(void);
void history_commit(bool game);
