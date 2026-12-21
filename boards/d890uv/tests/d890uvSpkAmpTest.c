// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The AT-D890UV's speaker amplifier (spk_amp.h): on for open squelch or the broadcast receiver, off at volume 0, off
// while Bluetooth takes the audio away, held by a beep
#include <stdio.h>
#include "spk_amp.h"

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	spk_amp_in_t s = { .rx_audio = true, .vol_pct = 50 };
	CHECK(spk_amp_on(&s));

	// Volume 0 mutes: FM with the squelch open, and the broadcast receiver
	s.vol_pct = 0;
	CHECK(!spk_amp_on(&s));
	s.vol_pct = 1;
	CHECK(spk_amp_on(&s));
	s = (spk_amp_in_t){ .bcast_heard = true, .vol_pct = 0 };
	CHECK(!spk_amp_on(&s));
	s.vol_pct = 30;
	CHECK(spk_amp_on(&s));
	s.keyed = true;
	CHECK(!spk_amp_on(&s));

	// Squelch shut, APRS muted, Bluetooth away: off at any volume
	s = (spk_amp_in_t){ .vol_pct = 100 };
	CHECK(!spk_amp_on(&s));
	s = (spk_amp_in_t){ .rx_audio = true, .muted = true, .vol_pct = 100 };
	CHECK(!spk_amp_on(&s));
	s = (spk_amp_in_t){ .rx_audio = true, .bt_away = true, .vol_pct = 100 };
	CHECK(!spk_amp_on(&s));

	// A beep holds the amplifier at its own level
	s = (spk_amp_in_t){ .beeping = true, .vol_pct = 0 };
	CHECK(spk_amp_on(&s));
	s.bt_away = true;
	CHECK(spk_amp_on(&s));

	if (failures) {
		printf("d890uvSpkAmpTest: %d failures\n", failures);
		return 1;
	}
	printf("d890uvSpkAmpTest: all passed\n");
	return 0;
}
