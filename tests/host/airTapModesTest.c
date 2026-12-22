// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Every air mode on one sample tap pair (core/air/air_tap.c) with a board's soft modem offset
// (hal_radio_t.air_tx_shift): each one's profile transmits through the tap (AIR_FIT_TX), so its session is an open tap,
// which is what a board looks at to shift the carrier (air_shift_tune_hz); closed again, as in DMR and FM, no shift.
// The tap's numbers are those of m17TapTxTest, 24 kHz out and 16 kHz in
#include <stdio.h>
#include <string.h>

#include "air/air_framer.h"
#include "air/air_tap.h"
#include "dpmr/dpmr.h"
#include "m17/m17_rx.h"
#include "nxdn/nxdn.h"
#include "p25/p25.h"
#include "radio/air_shift.h"

static int failures, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t t_us;
static bool on(void) { return true; }
static void off(void) { }
static uint16_t rx_read(int16_t *b, uint16_t max) { memset(b, 0, max * sizeof *b); return 0; }
static uint16_t tx_write(const int16_t *b, uint16_t n) { (void)b; return n; }
static uint32_t now(void) { return t_us; }

static const hal_baseband_t bb = {
	.rx_rate_hz = 16000, .rx_channels = 1, .rx_lo_hz = 10, .rx_hi_hz = 2800, .rx_hp_hz = 80,
	.rx_start = on, .rx_read = rx_read, .rx_stop = off,
	.tx_rate_hz = 24000, .tx_lo_hz = 2, .tx_hi_hz = 2800, .tx_counts_per_khz = 2390, .tx_hp_dhz = 136,
	.tx_hp_hold_dhz = 20, .tx_settle_ms = 220, .tx_start = on, .tx_write = tx_write, .tx_stop = off, .now_us = now,
};
static air_softmodem_t sm;
static air_softmodem_tx_t sm_tx;
static const air_tap_cfg_t cfg = { .bb = &bb, .sm = &sm, .tx = &sm_tx };

static void event(const air_event_t *ev, void *ctx) { (void)ev; (void)ctx; }

#define HZ	446100000u
#define SHIFT	610

int main(void)
{
	static const struct { const char *name; const air_mode_t *mode; } modes[] = {
		{ "P25", &p25_air_mode }, { "NXDN 4800", &nxdn_air_mode }, { "NXDN 9600", &nxdn_air_mode_9600 },
		{ "M17", &m17_air_mode }, { "dPMR", &dpmr_air_mode },
	};

	air_tap_setup(&cfg);
	CHECK(!air_tap_is_open() && air_shift_tune_hz(HZ, air_tap_is_open(), SHIFT) == HZ, "no session: no shift");
	for (unsigned i = 0; i < sizeof modes / sizeof modes[0]; i++) {
		const air_profile_t *p = &modes[i].mode->profile;

		CHECK((air_tap.fit(p) & AIR_FIT_TX) != 0, "%s does not transmit through the tap", modes[i].name);
		CHECK(air_tap.open(p, event, NULL), "%s: open", modes[i].name);
		CHECK(air_shift_tune_hz(HZ, air_tap_is_open(), SHIFT) == HZ + SHIFT, "%s: no shift", modes[i].name);
		air_tap.close();
		CHECK(air_shift_tune_hz(HZ, air_tap_is_open(), SHIFT) == HZ, "%s closed: a shift", modes[i].name);
	}
	printf("# airTapModesTest: %d checks, %s\n", checks, failures ? "FAILED" : "PASSED");
	return failures != 0;
}
