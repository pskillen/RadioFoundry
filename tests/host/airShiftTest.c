// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Air TX shift setting (core/radio/air_shift.c, docs/spec/radio-features.md 6.1.1): the board's value as the
// default, 100 Hz a press, clamped to -2000..+3000, handed to the board's hal_radio_t.air_tx_shift; the synthesizer
// moved by it for an air transmission only
#include <stdio.h>
#include "radio/air_shift.h"

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static hal_radio_t radio = { .air_tx_shift_hz = 610 };
const board_t board = { .radio = &radio };

static int hook_calls;
static int32_t hook_hz;

static void hook(int32_t hz)
{
	hook_calls++;
	hook_hz = hz;
}

int main(void)
{
	// No board hook: no setting, a default of 0, nothing handed on
	CHECK(!air_shift_available());
	CHECK(air_shift_default() == 0);
	radio_set_air_shift(710);
	CHECK(hook_calls == 0);

	radio.air_tx_shift = hook;
	CHECK(air_shift_available());
	CHECK(air_shift_default() == 610);

	// A press steps 100 Hz from the current value, off the 100 Hz grid as the board's 610 is
	CHECK(air_shift_step(610, 1) == 710 && air_shift_step(710, 1) == 810);
	CHECK(air_shift_step(610, -1) == 510 && air_shift_step(10, -1) == -90 && air_shift_step(-90, -1) == -190);
	CHECK(air_shift_step(610, 0) == 610);
	// Clamped at both ends; a step back from an end leaves the grid it came on
	CHECK(air_shift_step(2910, 1) == 3000 && air_shift_step(3000, 1) == 3000 && air_shift_step(3000, -1) == 2900);
	CHECK(air_shift_step(-1990, -1) == -2000 && air_shift_step(-2000, -1) == -2000);
	CHECK(air_shift_clamp(-32768) == -2000 && air_shift_clamp(40000) == 3000 && air_shift_clamp(-615) == -615);

	// The board gets the clamped value
	radio_set_air_shift(-1300);
	CHECK(hook_calls == 1 && hook_hz == -1300);
	radio_set_air_shift(9000);
	CHECK(hook_calls == 2 && hook_hz == 3000);

	// The synthesizer: shifted for an air transmission, never for FM or DMR; either sign
	CHECK(air_shift_tune_hz(439125000u, true, 610) == 439125610u);
	CHECK(air_shift_tune_hz(439125000u, false, 610) == 439125000u);
	CHECK(air_shift_tune_hz(439125000u, true, -1300) == 439123700u);
	CHECK(air_shift_tune_hz(439125000u, false, -1300) == 439125000u);
	CHECK(air_shift_tune_hz(145500000u, true, 0) == 145500000u);

	if (failures) {
		printf("airShiftTest: %d failures\n", failures);
		return 1;
	}
	printf("airShiftTest: all passed\n");
	return 0;
}
