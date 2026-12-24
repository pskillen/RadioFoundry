// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// TEST ONLY (CONFIG_BT_MIC_TEST): the bench's choices and the record of the last PTT over (hal_mic_test.h), from
// the switch's writes and the lines to and from the Bluetooth module. Pure, for the host test
#ifndef D890UV_MIC_TEST_H
#define D890UV_MIC_TEST_H

#include <string.h>
#include "hal_mic_test.h"

// The headset microphone's lines (mux_lines.h: PA1, PE0, PD2, PD1, PD0) by choice. None is proven to carry it
static const uint8_t mic_test_lines[MIC_TEST_PATHS] = {
	0x1A,	// A: PA1, PE0, PD1: the radio's microphone off, the modulation still in
	0x18,	// B: PA1, PE0: PD1 low too (no DMR voice was decoded with PE0 alone, so this may send silence)
	0x12,	// C: PA1, PD1: the radio's microphone left connected, as 7bd460846 did
	0x1B,	// D: state 7's lines and PA1: the radio's microphone off, and state 7 has a recorded DMR decode (mux_lines.h)
};

#define MIC_TEST_REPLY_MS	2000u
#define MIC_TEST_SCANS		8u

typedef struct {
	mic_test_over_t cur;
	bool keyed, link;
	uint8_t pending;		// the line awaiting its reply: 1 AT+AUDIO=1, 2 AT+MICEN=1, 0 none
	uint8_t audio;			// the latest reply to AT+AUDIO=1: the link may be open long before an over
	uint32_t key_ms, sent_ms;
	char word[9], cod[7];		// mic_test_over_t's
	char scan_addr[MIC_TEST_SCANS][12], scan_cod[MIC_TEST_SCANS][7];
	uint8_t scan_next;
} mic_test_t;

// The switch went to voice transmit from receive or idle; ptt: a PTT is held. A transmission the radio makes on its
// own (an APRS beacon, DMR data) isn't recorded: the last over stays
static inline void mic_test_key(mic_test_t *t, uint32_t now, bool ptt)
{
	if (!ptt) {
		t->keyed = false;
		return;
	}
	memset(&t->cur, 0, sizeof(t->cur));
	t->cur.over = true;
	t->cur.route_on_ms = MIC_TEST_ROUTE_NONE;
	t->cur.route_off_ms = MIC_TEST_ROUTE_NONE;
	t->cur.audio = t->audio;
	t->cur.link_ms = t->link ? MIC_TEST_LINK_BEFORE : MIC_TEST_LINK_NEVER;
	t->keyed = true;
	t->key_ms = now;
}

static inline void mic_test_unkey(mic_test_t *t)
{
	t->keyed = false;
}

// Voice transmit's lines went out; headset: with the headset's microphone routed
static inline void mic_test_lines_out(mic_test_t *t, bool headset, uint8_t path, uint8_t lines, uint32_t now)
{
	if (!t->keyed) {
		return;
	}
	if (headset) {
		if (t->cur.route_on_ms == MIC_TEST_ROUTE_NONE) {
			t->cur.route_on_ms = (int32_t)(now - t->key_ms);
		}
		t->cur.route_off_ms = MIC_TEST_ROUTE_NONE;
	} else if (t->cur.route_on_ms != MIC_TEST_ROUTE_NONE) {
		if (t->cur.route_off_ms == MIC_TEST_ROUTE_NONE) {
			t->cur.route_off_ms = (int32_t)(now - t->key_ms);
		}
		return;		// the headset's lines stay on record
	}
	t->cur.path = path;
	t->cur.lines = lines;
}

static inline bool mic_test_is(const char *s, uint16_t n, const char *what)
{
	size_t k = strlen(what);
	return n >= k && memcmp(s, what, k) == 0;
}

// A command sent to the module (another's reply would come first: nothing is awaited any more)
static inline void mic_test_sent(mic_test_t *t, const char *s, uint16_t n, uint32_t now)
{
	if (!mic_test_is(s, n, "AT+")) {
		return;
	}
	t->pending = 0;
	if (mic_test_is(s, n, "AT+AUDIO=1")) {
		t->pending = 1;
		t->audio = MIC_TEST_REPLY_NONE;
		if (t->keyed) {
			t->cur.audio = MIC_TEST_REPLY_NONE;
		}
	} else if (mic_test_is(s, n, "AT+MICEN=1") && t->keyed) {
		t->pending = 2;
		t->cur.micen = MIC_TEST_REPLY_NONE;
	}
	t->sent_ms = now;
}

// "+SCAN:<address>,<class>,..." : the class, for when the address links
static inline void mic_test_scan(mic_test_t *t, const char *s)
{
	if (strlen(s) < 19u || s[12] != ',') {
		return;
	}
	unsigned i = 0;
	while (i < MIC_TEST_SCANS && memcmp(t->scan_addr[i], s, 12) != 0) {
		i++;
	}
	if (i == MIC_TEST_SCANS) {
		i = t->scan_next;
		t->scan_next = (uint8_t)((t->scan_next + 1u) % MIC_TEST_SCANS);
		memcpy(t->scan_addr[i], s, 12);
	}
	memcpy(t->scan_cod[i], s + 13, 6);
}

// "+CONN=<address>,<profile word or name>": an audio device's (not a PTT button's or a data link's)
static inline void mic_test_link(mic_test_t *t, const char *s)
{
	if (strlen(s) < 13u || s[12] != ',' || memcmp(s, "000000000000", 12) == 0 || strncmp(s + 13, "PTT", 3) == 0 ||
	    strncmp(s + 13, "HOST", 4) == 0 || strncmp(s + 13, "SPP", 3) == 0) {
		return;
	}
	strncpy(t->word, s + 13, sizeof(t->word) - 1u);
	memset(t->cod, 0, sizeof(t->cod));
	for (unsigned i = 0; i < MIC_TEST_SCANS; i++) {
		if (memcmp(t->scan_addr[i], s, 12) == 0) {
			memcpy(t->cod, t->scan_cod[i], sizeof(t->cod));
		}
	}
}

// A line from the module, without its end
static inline void mic_test_heard(mic_test_t *t, const char *s, uint32_t now)
{
	uint8_t reply = strcmp(s, "OK") == 0 ? MIC_TEST_REPLY_OK :
			strcmp(s, "ERR") == 0 || strncmp(s, "+ERROR", 6) == 0 ? MIC_TEST_REPLY_ERR : MIC_TEST_REPLY_NONE;
	if (strncmp(s, "+SCAN", 5) == 0 && s[5] != '\0') {
		mic_test_scan(t, s + 6);
	} else if (strncmp(s, "+CONN", 5) == 0 && s[5] != '\0') {
		mic_test_link(t, s + 6);
	} else if (reply != MIC_TEST_REPLY_NONE) {
		if (t->pending != 0u && now - t->sent_ms < MIC_TEST_REPLY_MS) {
			if (t->pending == 2u) {
				t->cur.micen = reply;	// sent during the recorded over
			} else {
				t->audio = reply;
				if (t->keyed) {
					t->cur.audio = reply;
				}
			}
		}
		t->pending = 0;
	} else if (strncmp(s, "+AUDIO", 6) == 0 && strlen(s) > 7u) {
		t->link = s[7] == '1';
		if (t->link && t->keyed && t->cur.link_ms == MIC_TEST_LINK_NEVER) {
			t->cur.link_ms = (int32_t)(now - t->key_ms);
		}
	}
}

// How long the microphone is muted at this key-up, ms (choice 0..MIC_TEST_MUTES - 1); only FM voice from a PTT
static inline uint32_t mic_test_mute_ms(uint8_t choice, bool fm, bool ptt)
{
	static const uint8_t ms[MIC_TEST_MUTES] = { 0, 100, 250 };
	return fm && ptt && choice < MIC_TEST_MUTES ? ms[choice] : 0u;
}

// The mute's end: wait, then give the microphone its gain back (unmute: false when the chip didn't take it)
static inline void mic_test_unmute(uint32_t ms, void (*delay)(uint32_t ms), bool (*unmute)(void))
{
	if (ms == 0u) {
		return;
	}
	delay(ms);
	for (unsigned i = 0; i < 3u && !unmute(); i++) {
	}
}

// The last PTT over, the running one included
static inline void mic_test_shown(const mic_test_t *t, mic_test_over_t *out)
{
	*out = t->cur;
	memcpy(out->word, t->word, sizeof(out->word));
	memcpy(out->cod, t->cod, sizeof(out->cod));
}

#endif
