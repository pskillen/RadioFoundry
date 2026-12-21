// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Air TX shift (Settings > Advanced > Air TX shift; docs/spec/radio-features.md 6.1.1): the carrier shift, Hz, of a
// soft-modem transmission (P25, NXDN, YSF, M17) on a board whose modulation input pulls an air carrier off frequency.
// The board gives its own value (hal_radio_t.air_tx_shift_hz); the setting starts there and steps 100 Hz a press,
// -2000..+3000. FM and DMR never take it. A radio without the hook has no setting.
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
#define AIR_SHIFT_STEP_HZ	100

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

// Clamp to AIR_SHIFT_MIN_HZ..AIR_SHIFT_MAX_HZ. Not rounded to the step: the board's value needn't be on a 100 Hz grid
static inline int32_t air_shift_clamp(int32_t hz)
{
	return hz < AIR_SHIFT_MIN_HZ ? AIR_SHIFT_MIN_HZ : hz > AIR_SHIFT_MAX_HZ ? AIR_SHIFT_MAX_HZ : hz;
}

// One press from hz: dir > 0 up a step, dir < 0 down, clamped (610 -> 710, 610 -> 510)
static inline int32_t air_shift_step(int32_t hz, int dir)
{
	return air_shift_clamp(hz + (dir > 0 ? AIR_SHIFT_STEP_HZ : dir < 0 ? -AIR_SHIFT_STEP_HZ : 0));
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
