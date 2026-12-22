// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// core/ui/ui_svc_range.c: how far the channel's stored location is and which way, in the steps Home shows
// (docs/spec/position.md 8)
#include <stdio.h>
#include <string.h>
#include "codeplug/codeplug.h"
#include "position/position.h"
#include "ui/ui_svc.h"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static bool has, own_known;
static int32_t site_lat, site_lon, own_lat, own_lon;
static uint32_t serial = 1;
static unsigned reads;

uint32_t hal_millis(void) { return 5000; }
uint32_t codeplug_serial(void) { return serial; }
bool codeplug_channel_location(uint16_t number, int32_t *lat, int32_t *lon)
{
	(void)number;
	reads++;
	*lat = site_lat;
	*lon = site_lon;
	return has;
}
uint8_t position_fix(position_fix_t *out, uint32_t now_ms)
{
	(void)now_ms;
	memset(out, 0, sizeof *out);
	out->lat = own_lat;
	out->lon = own_lon;
	return own_known ? POSITION_SRC_GPS : POSITION_SRC_NONE;
}

// The site north (or, below 0, south) of us by about this many meters: a degree of latitude is 111,195 m
static bool north(int32_t meters, uint32_t *m, uint16_t *deg)
{
	site_lat = own_lat + (int32_t)((int64_t)meters * 10000000 / 111195);
	site_lon = own_lon;
	serial++;
	return ui_svc_channel_range(3, m, deg);
}

int main(void)
{
	uint32_t m = 0;
	uint16_t deg = 0;

	// Edinburgh to Glasgow: 67 km, a little south of west
	has = own_known = true;
	own_lat = 559533000; own_lon = -31883000;
	site_lat = 558642000; site_lon = -42518000;
	CHECK(ui_svc_channel_range(3, &m, &deg) && m > 66000 && m < 68000 && m % 100 == 0 && deg == 270);

	// The location is read once for a channel, again for another one or after a codeplug write
	reads = 0;
	CHECK(ui_svc_channel_range(3, &m, &deg) && reads == 0);
	CHECK(ui_svc_channel_range(4, &m, &deg) && reads == 1);
	serial++;
	CHECK(ui_svc_channel_range(4, &m, &deg) && reads == 2);

	// The steps: 10 m, 100 m, 1 km
	CHECK(north(853, &m, &deg) && m == 850 && deg == 0);
	CHECK(north(997, &m, &deg) && m == 1000);
	CHECK(north(-4320, &m, &deg) && m == 4300 && deg == 180);
	CHECK(north(99970, &m, &deg) && m == 100000);
	CHECK(north(250400, &m, &deg) && m == 250000);
	CHECK(north(998000, &m, &deg) && m == 998000);
	CHECK(!north(1005000, &m, &deg));

	// Nothing to say: our position unknown, no location
	CHECK(north(5000, &m, &deg));
	own_known = false;
	CHECK(!ui_svc_channel_range(3, &m, &deg));
	own_known = true;
	CHECK(ui_svc_channel_range(3, &m, &deg));	// back with the fix, no codeplug change needed
	has = false;
	CHECK(!north(5000, &m, &deg));

	printf(failures ? "# channelRangeTest FAILED (%d)\n" : "# channelRangeTest PASSED\n", failures);
	return failures ? 1 : 0;
}
