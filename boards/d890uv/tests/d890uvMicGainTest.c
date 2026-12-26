// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The microphone's gain codes (mic_gain.h): FM with the boost, the digital modes without it, and never the mute code
#include <stdbool.h>
#include <stdio.h>
#include "mic_gain.h"

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	// The Mic gain setting's steps are 2 dB, 4 codes, and 5 is the level itself
	CHECK(mic_gain_code(MIC_GAIN_FM, 0) == 0x57);
	CHECK(mic_gain_code(MIC_GAIN_FM, 4 * (1 - 5)) == 0x47);
	CHECK(mic_gain_code(MIC_GAIN_FM, 4 * (10 - 5)) == 0x6B);
	CHECK(mic_gain_code(MIC_GAIN_DMR, 0) == 0x0D);
	CHECK(mic_gain_code(MIC_GAIN_DMR, 4 * (10 - 5)) == 0x21);
	for (int o = -128; o < 128; o++) {
		uint8_t fm = mic_gain_code(MIC_GAIN_FM, o), digital = mic_gain_code(MIC_GAIN_DMR, o);
		CHECK((fm & MIC_BOOST) != 0 && (fm & 0x80u) == 0 && (fm & 0x3Fu) <= MIC_PGA_MAX);
		CHECK(digital <= MIC_PGA_MAX);	// the boost clear too
	}
	if (failures != 0) {
		printf("d890uvMicGainTest: %d FAILED\n", failures);
		return 1;
	}
	printf("d890uvMicGainTest: all passed\n");
	return 0;
}
