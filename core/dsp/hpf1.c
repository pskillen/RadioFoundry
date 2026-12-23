// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The one-pole high-pass (hpf1.h)
#include "hpf1.h"

void hpf1_block(hpf1_t *f, uint16_t k12, const int16_t *in, int16_t *out, unsigned n)
{
	int32_t y = f->y, k = k12;
	int x1 = f->x1;

	for (unsigned i = 0; i < n; i++) {
		int x = in[i], d = x - x1;

		y = y - ((y * k + (y > 0 ? 4095 : 0)) >> 12) + d * 16 - ((d * k) >> 9);
		x1 = x;
		out[i] = fxp_sat16((y + 8) >> 4);
	}
	f->y = y;
	f->x1 = (int16_t)x1;
}

bool hpf1_live_block(hpf1_t *f, bool *live, uint16_t k12, const int16_t *in, int16_t *out, unsigned n)
{
	bool first = !*live;

	if (first) {
		int32_t sum = 0;

		for (unsigned i = 0; i < n; i++)
			sum += in[i];
		hpf1_reset(f, (int16_t)(sum / (int32_t)n));
		*live = true;
	}
	hpf1_block(f, k12, in, out, n);
	return first;
}
