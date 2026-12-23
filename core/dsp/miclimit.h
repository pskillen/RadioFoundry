// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Microphone gain with a peak limiter, for the PCM a vocoder's encoder is given (DMR's AMBE+2, M17's Codec 2 and P25's
// full rate; the gain is radio_mic_pcm_q8(), core/radio/mic_gain.h, raised by each codec's own input gain where it has
// one; docs/spec/radio-features.md 3.6).
//
// Why a limiter and not plain saturation: the gain exists because a board's microphone can reach the encoder about
// 13 dB under a commercial radio's level (one radio: -31 dBFS of loud speech against another maker's handheld's -18),
// and lifting that by 12 dB puts a shout's peaks past full scale. Clipped peaks reach the encoder as a harsh
// square edge it codes as a buzz; a gain that steps down for that block codes as the same speech a little quieter.
//
// One gain for a whole block, never more than the set gain and never so much that the block's largest sample passes
// MICLIMIT_CEILING. It falls at once (the block that needs less gets less: no look-ahead, so the step falls on a
// block edge) and recovers by MICLIMIT_RELEASE_Q8 a block, ramped sample by sample through the block so the rise has
// no step. The ramp ends at a gain the block's own peak allows, so no sample in it passes the ceiling either. With the
// set gain at or under unity and the input under the ceiling it is a plain multiply.
//
// Header only and allocation free: an audio callback runs it on its own blocks.
#ifndef MICLIMIT_H
#define MICLIMIT_H

#include <stdbool.h>
#include <stdint.h>

#define MICLIMIT_UNITY		256u	// Q8
#define MICLIMIT_CEILING	28000	// the largest sample out, about -1.4 dBFS: a little room under the encoder's clip
// The recovery a block, Q8 of the gain: 271/256 is +0.49 dB, so a 12 dB cut recovers in about 25 blocks (0.5 s at
// 20 ms): slow enough that a syllable after a loud one isn't pumped up between them
#define MICLIMIT_RELEASE_Q8	271u
// Key-up: blocks (20 ms) an encoder takes silence in place of the mic once the board has keyed, the limiter left alone.
// The board's tx() can move its mic route (one radio's ADC steps by about 20k) while the PCM stream runs, and through
// the gain that step would cut the limiter for half a second. Three: the block the encoder sees first (the switch
// moved during its capture or before), the next (it moved after that block's interrupt, before its callback ran), and
// one for the ADC and the analogue path to settle. 60 ms of key-up, silent on air
#define MICLIMIT_KEYUP_BLOCKS	3u
// dB range of miclimit_db_q8: wide enough for a board's trim (up to 24) plus the setting's -10..+10, plus a codec's
// input gain (m17Voice.h, p25Voice.h). 48 dB is the most a Q8 gain in 16 bits holds, and full scale times it still
// fits the block's 32-bit product
#define MICLIMIT_DB_MIN		(-12)
#define MICLIMIT_DB_MAX		48

typedef struct {
	uint16_t gain_q8;	// the gain at the end of the last block
	uint16_t low_q8;	// the lowest gain since the reset: how hard the limiter worked in this transmission
	uint16_t peak_in;	// the largest input sample (absolute) since the reset
	uint16_t peak_out;	// the largest output sample (absolute) since the reset: never over MICLIMIT_CEILING
	uint32_t limited;	// blocks given less than the set gain since the reset
} miclimit_t;

// 256 x 10^(db/20), rounded, for db in MICLIMIT_DB_MIN..MAX (clamped): the gain of a dB setting
uint16_t miclimit_db_q8(int db);

// A Q8 gain raised by db (the board's gain, then a codec's input gain): q8 times the gain of db, rounded, held to the
// table's top
uint16_t miclimit_add_db(uint16_t q8, int db);

// The nearest whole dB to a Q8 gain within the table's range (for the debug link: the limiter's lowest gain)
int miclimit_q8_db(uint16_t q8);

// A new transmission: starts at the set gain, the statistics cleared
static inline void miclimit_reset(miclimit_t *l, uint16_t set_q8)
{
	l->gain_q8 = set_q8;
	l->low_q8 = set_q8;
	l->peak_in = 0;
	l->peak_out = 0;
	l->limited = 0;
}

// out[i] = in[i] x the block's gain / 256 (in and out may be the same buffer). set_q8 is the gain wanted; the
// gain used never passes it, nor what the block's peak allows. Returns the gain at the block's end
uint16_t miclimit_block(miclimit_t *l, uint16_t set_q8, const int16_t *in, int16_t *out, uint16_t n);

// A gain on played audio (decoded voice to the speaker): set_q8 on each block while playing; between plays the limiter
// starts over, so each one starts at the full gain. At or under unity nothing is changed
void miclimit_play_block(miclimit_t *l, uint16_t set_q8, bool playing, int16_t *buf, uint16_t n);

#endif
