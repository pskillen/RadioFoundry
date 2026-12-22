// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// How far the channel's stored location is and which way (ui_svc.h, docs/spec/position.md 8): the codeplug's location
// against the position service's
#include "config.h"
#if CONFIG_CHANNEL_RANGE
#include "ui_svc.h"
#include "codeplug/codeplug.h"
#include "dmr/call/dmr_lc.h"
#include "position/position.h"
#include "hal_time.h"

#define RANGE_MAX_M	999500u	// from here it would read 1000 km: a site that far says nothing

bool ui_svc_channel_range(uint16_t number, uint32_t *m, uint16_t *deg)
{
	// The location is read when the channel or the codeplug changes, not every second
	static uint32_t at_serial;
	static int32_t lat, lon;
	static uint16_t at;
	static bool has;
	position_fix_t own;

	uint32_t serial = codeplug_serial();
	if (number != at || serial != at_serial) {
		at = number;
		at_serial = serial;
		has = codeplug_channel_location(number, &lat, &lon);
	}
	if (!has || position_fix(&own, hal_millis()) == POSITION_SRC_NONE) {
		return false;
	}
	dmr_gps_range(own.lat, own.lon, lat, lon, m, deg);
	if (*m >= RANGE_MAX_M) {
		return false;
	}
	// The steps shown, so a fix that wanders by a few meters doesn't redraw Home: 10 m, 100 m from 1 km, 1 km from
	// 100 km, and the eight compass points
	uint32_t step = *m < 995u ? 10u : *m < 99950u ? 100u : 1000u;
	*m = (*m + step / 2u) / step * step;
	*deg = (uint16_t)(((*deg * 2u + 45u) / 90u % 8u) * 45u);
	return true;
}
#endif
