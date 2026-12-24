// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The analog path switch (radio_d890uv.c): the levels of its lines (PA1, PE0, PD2, PD1, PD0 as bits 4..0) in each
// state, and what a Bluetooth hands-free route (BT_ROUTE_*) makes of them. Pure, for the host test.
//
// The radio's default is state 5. PD1 takes PB9's PWM into the modulator (a tone on PB9 is heard off air in states 2
// and 3, not in 0, 1, 4 or 5). PD1 with PD0 also take the baseband's modulation there: a DMR call is decoded off air in
// states 3, 6 and 7, none of its voice bursts in 0, 5 or with PE0 alone. State 6 is the one that also connects the
// microphone.
// PE0 low connects the microphone to the baseband's microphone input (PD0 low; state 6, and lines 0x00, 0x04, 0x10,
// 0x14): voice there reads 20-390 rms of 32768 in its 8 kHz samples, at idle and in a DMR call alike. PE0 high leaves
// the input quiet (rms 2-6, states 0, 1, 2, 5 and 7); PE0 low with PD0 high gives full-scale white noise (states 3 and
// 4). A plug in the accessory jack cuts the microphone off in every state. FM voice goes the DMR way too: the
// microphone into the baseband, its codec's line output into the modulator (state 6, d890uv_modem_fm_tx); no state
// connects the microphone directly.
//
// PA1 high takes the Bluetooth module's audio
#ifndef D890UV_MUX_LINES_H
#define D890UV_MUX_LINES_H

#include <stdint.h>
#include "bluetooth/bt_dev.h"

static const uint8_t mux_states[8] = { 0x0C, 0x1C, 0x0A, 0x03, 0x01, 0x0C, 0x02, 0x0B };
#define MUX_LINE_PA1	0x10u
#define MUX_DEFAULT	5u
#define MUX_DMR_RX	5u	// DMR receive: the default, the baseband's microphone input connected
#define MUX_DMR_TX	6u	// DMR and air transmit: the baseband's modulation and PB9 in, the microphone connected (PE0 low, PD1)
#define MUX_TX_MIC	6u	// FM voice: the baseband's line output (the microphone through its codec) in
#define MUX_TX_TAP	2u	// PB9 alone into the modulator, the microphone off the baseband (PE0 high): APRS's tones and FM's tones

// Voice transmit (state 6) from a module's microphone: PA1 for its audio, PE0 high so the radio's own microphone is
// off, PD1 so the modulation still gets in. NOT PROVEN: which levels carry the module's microphone to the baseband in
// transmit has not been measured
#define MUX_BT_MIC	0x1Au

// The lines of a state with a route set; headset_mic: those of voice transmit from the module's microphone. In voice
// transmit only that route counts: any other leaves the radio's microphone exactly as with no route (a received call's
// route is still set for a moment at a key-up)
static inline uint8_t d890uv_mux_lines(uint8_t state, uint8_t route, uint8_t headset_mic)
{
	uint8_t v = mux_states[state];
	if (state == MUX_DMR_TX) {
		return route == BT_ROUTE_TX ? headset_mic : v;
	}
	return route != BT_ROUTE_NONE ? (uint8_t)(v | MUX_LINE_PA1) : v;
}

#endif
