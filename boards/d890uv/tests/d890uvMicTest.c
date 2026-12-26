// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// TEST ONLY: each headset microphone choice's lines in voice transmit and nowhere else, and the record of the last
// headset over (mic_test.h)
#include <stdio.h>
#include "mux_lines.h"
#include "mic_test.h"

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static void test_paths(void)
{
	static const uint8_t want[] = { 0x1A, 0x18, 0x12, 0x1B };
	CHECK(MIC_TEST_PATHS == sizeof(want));
	static const uint8_t voice[] = { MUX_TX_MIC, MUX_DMR_TX };	// FM; DMR and the air modes
	for (unsigned p = 0; p < sizeof(want) && p < MIC_TEST_PATHS; p++) {
		for (unsigned v = 0; v < sizeof(voice); v++) {
			CHECK(d890uv_mux_lines(voice[v], BT_ROUTE_TX, mic_test_lines[p]) == want[p]);
			CHECK(d890uv_mux_lines(voice[v], BT_ROUTE_NONE, mic_test_lines[p]) == 0x02);
			CHECK(d890uv_mux_lines(voice[v], BT_ROUTE_RX, mic_test_lines[p]) == 0x02);
		}
		CHECK(d890uv_mux_lines(MUX_TX_TAP, BT_ROUTE_TX, mic_test_lines[p]) == 0x1A);
		CHECK(d890uv_mux_lines(MUX_DEFAULT, BT_ROUTE_NONE, mic_test_lines[p]) == 0x0C);
		CHECK(d890uv_mux_lines(MUX_DEFAULT, BT_ROUTE_RX, mic_test_lines[p]) == 0x1C);
	}
}

#define SENT(s, at)	mic_test_sent(&t, s "\r\n", sizeof(s "\r\n") - 1u, at)

static void test_log(void)
{
	mic_test_t t;
	mic_test_over_t o;
	memset(&t, 0, sizeof(t));
	mic_test_shown(&t, &o);
	CHECK(!o.headset);
	// From idle: the link and the microphone path asked after the key-up
	mic_test_key(&t, 1000, true);
	mic_test_headset(&t, 0, 0x1A);
	SENT("AT+AUDIO=1", 1010);
	mic_test_heard(&t, "OK", 1040);
	mic_test_heard(&t, "+AUDIO:1", 1120);
	SENT("AT+MICEN=1", 1260);
	mic_test_heard(&t, "ERR", 1280);
	mic_test_unkey(&t);
	mic_test_shown(&t, &o);
	CHECK(o.headset && o.path == 0 && o.lines == 0x1A);
	CHECK(o.audio == MIC_TEST_REPLY_OK && o.micen == MIC_TEST_REPLY_ERR && o.link_ms == 120);
	// A received call, then an over from the radio's own microphone: the headset's stays
	SENT("AT+AUDIO=1", 2000);
	mic_test_heard(&t, "ERR", 2010);
	mic_test_key(&t, 3000, true);
	mic_test_unkey(&t);
	mic_test_shown(&t, &o);
	CHECK(o.audio == MIC_TEST_REPLY_OK && o.link_ms == 120);
	// The link open before the key-up, no answer to the microphone path; another command takes the reply
	mic_test_key(&t, 9000, true);
	mic_test_headset(&t, 2, 0x12);
	SENT("AT+MICEN=1", 9010);
	SENT("AT+VER?", 9300);
	mic_test_heard(&t, "OK", 9320);
	mic_test_shown(&t, &o);
	CHECK(o.path == 2 && o.lines == 0x12 && o.link_ms == MIC_TEST_LINK_BEFORE);
	CHECK(o.audio == MIC_TEST_REPLY_ERR && o.micen == MIC_TEST_REPLY_NONE);
	// Never reported open
	mic_test_unkey(&t);
	mic_test_heard(&t, "+AUDIO:0", 9500);
	mic_test_key(&t, 12000, true);
	mic_test_headset(&t, 1, 0x18);
	mic_test_shown(&t, &o);
	CHECK(o.path == 1 && o.link_ms == MIC_TEST_LINK_NEVER);
	// Transmissions no PTT started (a beacon, DMR data), with the headset routed: nothing of the record changes
	mic_test_word(&t, 1);
	SENT("AT+MICEN=1", 12010);
	mic_test_heard(&t, "OK", 12020);
	mic_test_unkey(&t);
	mic_test_key(&t, 20000, false);
	mic_test_headset(&t, 3, 0x1B);
	mic_test_word(&t, 2);
	SENT("AT+AUDIO=1", 20010);
	mic_test_heard(&t, "OK", 20020);
	mic_test_heard(&t, "+AUDIO:1", 20030);
	SENT("AT+MICEN=1", 20040);
	mic_test_heard(&t, "ERR", 20050);
	mic_test_shown(&t, &o);
	CHECK(o.path == 1 && o.lines == 0x18 && o.fm_word == 1);
	CHECK(o.audio == MIC_TEST_REPLY_ERR && o.micen == MIC_TEST_REPLY_OK && o.link_ms == MIC_TEST_LINK_NEVER);
}

int main(void)
{
	test_paths();
	test_log();
	if (failures != 0) {
		printf("d890uvMicTest: %d FAILED\n", failures);
		return 1;
	}
	printf("d890uvMicTest: all passed\n");
	return 0;
}
