// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Soft modem offset (Settings > Advanced > Soft modem offset; docs/spec/radio-features.md 6.1.1): the carrier shift, Hz,
// of a soft-modem transmission (P25, NXDN, YSF: an air session keyed in FM), for a board whose modulation input pulls
// the air carrier off frequency by an amount that differs from radio to radio. The board gives its own value
// (hal_radio_t.air_tx_shift_hz), which the setting reads until the user changes it; -2000..+3000, 10 Hz a step, 0 no
// shift at all. FM and DMR never take it. A radio without the hook has no setting.
//
// Threading: any task. RAM only: the UI stores the setting (settings_t.air_shift_adj_hz, the difference from the
// board's value) and applies it at start-up.
#ifndef RADIO_AIR_SHIFT_H
#define RADIO_AIR_SHIFT_H

#include <stdint.h>
#include <stdbool.h>
#include "board.h"
#include "config.h"

#define AIR_SHIFT_MIN_HZ	(-2000)
#define AIR_SHIFT_MAX_HZ	3000
#define AIR_SHIFT_STEP_HZ	10

// The radio has the shift (never without CONFIG_AIR_TX_SHIFT, so its callers fold away)
static inline bool air_shift_available(void)
{
	return CONFIG_AIR_TX_SHIFT && board.radio != NULL && board.radio->air_tx_shift != NULL;
}

// The board's own shift: what the setting reads until the user changes it (0 without the hook)
static inline int32_t air_shift_default(void)
{
	return air_shift_available() ? board.radio->air_tx_shift_hz : 0;
}

// Clamp to AIR_SHIFT_MIN_HZ..AIR_SHIFT_MAX_HZ. Not rounded to the step, so a board's own value off the 10 Hz grid
// survives a round trip through the store
static inline int32_t air_shift_clamp(int32_t hz)
{
	return hz < AIR_SHIFT_MIN_HZ ? AIR_SHIFT_MIN_HZ : hz > AIR_SHIFT_MAX_HZ ? AIR_SHIFT_MAX_HZ : hz;
}

// The frequency a board programs its synthesizer with to transmit on hz: moved by shift_hz for an air transmission,
// unchanged for FM and DMR
static inline uint32_t air_shift_tune_hz(uint32_t hz, bool air, int32_t shift_hz)
{
	return air ? (uint32_t)((int64_t)hz + shift_hz) : hz;
}

#if CONFIG_AIR_TX_SHIFT
// Set the shift (clamped) and hand it to the board. It takes effect at the next air key-up
void radio_set_air_shift(int32_t hz);
#else
static inline void radio_set_air_shift(int32_t hz) { (void)hz; }
#endif

#endif
