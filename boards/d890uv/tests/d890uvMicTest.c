// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// TEST ONLY: each headset microphone choice's lines in voice transmit and nowhere else, and the record of the last
// PTT over, and the key-up mute (mic_test.h)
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
	CHECK(!o.over);
	// An over the headset is never routed for: it shows, as the radio's
	mic_test_key(&t, 100, true);
	mic_test_lines_out(&t, false, 1, 0x02, 100);
	mic_test_unkey(&t);
	mic_test_shown(&t, &o);
	CHECK(o.over && o.route_on_ms == MIC_TEST_ROUTE_NONE && o.path == 1 && o.lines == 0x02);
	// From idle: the route, the link and the microphone path after the key-up
	mic_test_key(&t, 1000, true);
	mic_test_lines_out(&t, false, 0, 0x02, 1000);
	mic_test_lines_out(&t, true, 0, 0x1A, 1010);
	SENT("AT+AUDIO=1", 1010);
	mic_test_heard(&t, "OK", 1040);
	mic_test_heard(&t, "+AUDIO:1", 1120);
	SENT("AT+MICEN=1", 1260);
	mic_test_heard(&t, "ERR", 1280);
	mic_test_shown(&t, &o);
	CHECK(o.route_on_ms == 10 && o.route_off_ms == MIC_TEST_ROUTE_NONE && o.path == 0 && o.lines == 0x1A);
	CHECK(o.audio == MIC_TEST_REPLY_OK && o.micen == MIC_TEST_REPLY_ERR && o.link_ms == 120);
	// The route ends before the over: when, and the headset's lines stay
	mic_test_lines_out(&t, false, 0, 0x02, 1500);
	mic_test_shown(&t, &o);
	CHECK(o.route_on_ms == 10 && o.route_off_ms == 500 && o.lines == 0x1A);
	// Transmissions no PTT started (a beacon, DMR data): nothing of the record changes
	mic_test_unkey(&t);
	mic_test_key(&t, 2000, false);
	mic_test_lines_out(&t, true, 3, 0x1B, 2000);
	SENT("AT+AUDIO=1", 2010);
	mic_test_heard(&t, "ERR", 2020);
	mic_test_heard(&t, "+AUDIO:1", 2030);
	SENT("AT+MICEN=1", 2040);
	mic_test_heard(&t, "OK", 2050);
	mic_test_shown(&t, &o);
	CHECK(o.path == 0 && o.lines == 0x1A && o.route_off_ms == 500);
	CHECK(o.audio == MIC_TEST_REPLY_OK && o.micen == MIC_TEST_REPLY_ERR && o.link_ms == 120);
	// The link open before the key-up, no answer to the microphone path; another command takes the reply
	mic_test_key(&t, 9000, true);
	mic_test_lines_out(&t, true, 2, 0x12, 9000);
	SENT("AT+MICEN=1", 9010);
	SENT("AT+VER?", 9300);
	mic_test_heard(&t, "OK", 9320);
	mic_test_shown(&t, &o);
	CHECK(o.path == 2 && o.lines == 0x12 && o.route_on_ms == 0 && o.link_ms == MIC_TEST_LINK_BEFORE);
	CHECK(o.audio == MIC_TEST_REPLY_ERR && o.micen == MIC_TEST_REPLY_NONE);
	// Never reported open
	mic_test_unkey(&t);
	mic_test_heard(&t, "+AUDIO:0", 9500);
	mic_test_key(&t, 12000, true);
	mic_test_shown(&t, &o);
	CHECK(o.link_ms == MIC_TEST_LINK_NEVER);
}

static uint32_t waited;
static int unmutes, unmute_fails;

static void fake_delay(uint32_t ms)
{
	waited += ms;
}

static bool fake_unmute(void)
{
	unmutes++;
	return unmutes > unmute_fails;
}

static void test_mute(void)
{
	CHECK(mic_test_mute_ms(0, true, true) == 0 && mic_test_mute_ms(1, true, true) == 100);
	CHECK(mic_test_mute_ms(2, true, true) == 250 && mic_test_mute_ms(3, true, true) == 0);
	CHECK(mic_test_mute_ms(2, false, true) == 0 && mic_test_mute_ms(2, true, false) == 0);
	mic_test_unmute(0, fake_delay, fake_unmute);
	CHECK(waited == 0 && unmutes == 0);
	mic_test_unmute(100, fake_delay, fake_unmute);
	CHECK(waited == 100 && unmutes == 1);
	// The chip busy: tried again
	unmutes = 0;
	unmute_fails = 2;
	mic_test_unmute(250, fake_delay, fake_unmute);
	CHECK(waited == 350 && unmutes == 3);
}

// What the link said, and the class a scan gave its address
static void test_said(void)
{
	mic_test_t t;
	mic_test_over_t o;
	memset(&t, 0, sizeof(t));
	mic_test_heard(&t, "+CONN=0123456789AB,HF", 0);
	mic_test_shown(&t, &o);
	CHECK(strcmp(o.word, "HF") == 0 && o.cod[0] == '\0');
	mic_test_heard(&t, "+SCAN:0123456789AB,240418,-50,A headset", 0);
	for (char c = '1'; c <= '4'; c++) {
		char s[] = "+SCAN:00000000000x,200404,-60,";
		s[17] = c;
		mic_test_heard(&t, s, 0);
	}
	mic_test_heard(&t, "+CONN:0123456789AB,OpenRun by Shokz", 0);
	// A button, a host and the query's "no link" answer are not the audio device
	mic_test_heard(&t, "+CONN=CCCCCCCCCCCC,PTT", 0);
	mic_test_heard(&t, "+CONN=CCCCCCCCCCCC,SPP", 0);
	mic_test_heard(&t, "+CONN=000000000000,AG", 0);
	mic_test_key(&t, 100, true);
	mic_test_shown(&t, &o);
	CHECK(strcmp(o.word, "OpenRun ") == 0 && strcmp(o.cod, "240418") == 0 && o.over);
}

int main(void)
{
	test_said();
	test_mute();
	test_paths();
	test_log();
	if (failures != 0) {
		printf("d890uvMicTest: %d FAILED\n", failures);
		return 1;
	}
	printf("d890uvMicTest: all passed\n");
	return 0;
}
