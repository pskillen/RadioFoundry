// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The AT-D890UV's speaker amplifier (PC12): whether it is on. The level device's lowest code still plays, so the
// amplifier is the only mute at volume 0, as on the stock firmware
#ifndef D890UV_SPK_AMP_H
#define D890UV_SPK_AMP_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
	bool rx_audio;		// the receiver's audio is open (squelch)
	bool bcast_heard;	// the broadcast receiver plays
	bool keyed;
	bool muted;		// APRS audio muted
	bool bt_away;		// Bluetooth carries the audio and the radio's speaker doesn't play along
	uint8_t vol_pct;	// the volume, 0 = mute
	bool beeping;		// a beep, at its own level (the core sends none at volume 0)
} spk_amp_in_t;

static inline bool spk_amp_on(const spk_amp_in_t *s)
{
	return ((s->rx_audio || (s->bcast_heard && !s->keyed)) && !s->muted && !s->bt_away && s->vol_pct != 0u) ||
	       s->beeping;
}

#endif
