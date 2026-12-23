// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The microphone gain's table and peak limiter (miclimit.h). One copy: the voice paths, the settings and the debug link
// share it
#include "miclimit.h"

uint16_t miclimit_db_q8(int db)
{
	static const uint16_t q8[MICLIMIT_DB_MAX - MICLIMIT_DB_MIN + 1] = {
		64, 72, 81, 91, 102, 114, 128, 144, 162, 181, 203, 228,			// -12..-1
		256, 287, 322, 362, 406, 455, 511, 573, 643, 722, 810, 908,		// 0..11
		1019, 1144, 1283, 1440, 1615, 1812, 2033, 2282, 2560, 2872, 3223, 3616,	// 12..23
		4057, 4552, 5108, 5731, 6430, 7215, 8095, 9083, 10192, 11435,		// 24..33
		12830, 14396, 16153, 18123, 20335, 22816, 25600, 28724, 32228,		// 34..42
		36161, 40573, 45524, 51079, 57311, 64304,				// 43..48
	};
	_Static_assert(sizeof q8 / sizeof q8[0] == MICLIMIT_DB_MAX - MICLIMIT_DB_MIN + 1, "one entry a dB");
	if (db < MICLIMIT_DB_MIN) {
		db = MICLIMIT_DB_MIN;
	} else if (db > MICLIMIT_DB_MAX) {
		db = MICLIMIT_DB_MAX;
	}
	return q8[db - MICLIMIT_DB_MIN];
}

uint16_t miclimit_add_db(uint16_t q8, int db)
{
	uint32_t g = ((uint32_t)q8 * miclimit_db_q8(db) + 128u) / 256u;
	uint32_t top = miclimit_db_q8(MICLIMIT_DB_MAX);

	return (uint16_t)(g > top ? top : g);
}

int miclimit_q8_db(uint16_t q8)
{
	int best = MICLIMIT_DB_MIN;
	uint32_t best_err = 0xFFFFFFFFu;
	for (int db = MICLIMIT_DB_MIN; db <= MICLIMIT_DB_MAX; db++) {
		uint16_t g = miclimit_db_q8(db);
		uint32_t err = g > q8 ? (uint32_t)(g - q8) * 256u / g : (uint32_t)(q8 - g) * 256u / q8;	// relative
		if (err < best_err) {
			best_err = err;
			best = db;
		}
	}
	return best;
}

uint16_t miclimit_block(miclimit_t *l, uint16_t set_q8, const int16_t *in, int16_t *out, uint16_t n)
{
	uint32_t peak = 0;
	for (uint16_t i = 0; i < n; i++) {
		int32_t v = in[i];
		uint32_t a = (uint32_t)(v < 0 ? -v : v);
		if (a > peak) {
			peak = a;
		}
	}
	if (peak > l->peak_in) {
		l->peak_in = (uint16_t)(peak > 0xFFFFu ? 0xFFFFu : peak);
	}
	uint32_t prev = l->gain_q8;
	uint32_t target = (prev * MICLIMIT_RELEASE_Q8) / 256u;	// the most it may recover by in this block
	if (target <= prev) {
		target = prev + 1u;	// a gain too small for the ratio to move it still recovers
	}
	if (target > set_q8) {
		target = set_q8;
	}
	if (peak > 0) {
		uint32_t allowed = ((uint32_t)MICLIMIT_CEILING * 256u) / peak;	// rounded down: peak x allowed / 256 <= ceiling
		if (target > allowed) {
			target = allowed;
		}
	}
	uint32_t out_peak = 0;
	if (target < prev || n == 0) {
		// Falling (or the set gain lowered): the whole block at the new gain, which its peak allows
		for (uint16_t i = 0; i < n; i++) {
			int32_t v = ((int32_t)in[i] * (int32_t)target) / 256;
			uint32_t a = (uint32_t)(v < 0 ? -v : v);
			out_peak = a > out_peak ? a : out_peak;
			out[i] = (int16_t)v;
		}
	} else {
		// Rising or steady: prev to target across the block; every sample's gain is at most target
		int32_t span = (int32_t)target - (int32_t)prev;
		for (uint16_t i = 0; i < n; i++) {
			int32_t g = (int32_t)prev + (span * (int32_t)(i + 1u)) / (int32_t)n;
			int32_t v = ((int32_t)in[i] * g) / 256;
			uint32_t a = (uint32_t)(v < 0 ? -v : v);
			out_peak = a > out_peak ? a : out_peak;
			out[i] = (int16_t)v;
		}
	}
	if (out_peak > l->peak_out) {
		l->peak_out = (uint16_t)out_peak;
	}
	if (target < set_q8) {
		l->limited++;
	}
	if (target < l->low_q8) {
		l->low_q8 = (uint16_t)target;
	}
	l->gain_q8 = (uint16_t)target;
	return (uint16_t)target;
}

void miclimit_play_block(miclimit_t *l, uint16_t set_q8, bool playing, int16_t *buf, uint16_t n)
{
	if (!playing || set_q8 <= MICLIMIT_UNITY) {
		miclimit_reset(l, set_q8);
		return;
	}
	(void)miclimit_block(l, set_q8, buf, buf, n);
}
