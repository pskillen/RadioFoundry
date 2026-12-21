// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Soft modem offset (air_shift.h; docs/spec/radio-features.md 6.1.1)
#include "radio/air_shift.h"
#if CONFIG_AIR_TX_SHIFT

void radio_set_air_shift(int32_t hz)
{
	if (air_shift_available()) {
		board.radio->air_tx_shift(air_shift_clamp(hz));
	}
}
#endif
