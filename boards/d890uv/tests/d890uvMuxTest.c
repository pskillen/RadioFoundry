// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The analog path switch's lines (mux_lines.h) under a Bluetooth headset, with the device layer and the AT+ command set
// driving the route as on the radio: the key-up and the route in either order, every speaker and microphone choice, and
// the commands the module gets for a headset transmission
#include <stdio.h>
#include <string.h>
#include "bluetooth/bt_dev.h"
#include "bluetooth/cmd_at/bt_cmd_at.h"
#include "hal_time.h"
#include "mux_lines.h"

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static uint32_t now;

uint32_t hal_millis(void)
{
	return now;
}

void hal_delay_ms(uint32_t ms)
{
	now += ms;
}

void bt_dev_task_lock(void) {}
void bt_dev_task_unlock(void) {}

// The radio: the switch's state, the route set and the lines they give, as radio_d890uv.c writes them
static uint8_t state = MUX_DEFAULT, route = BT_ROUTE_NONE, radio_audio = BT_RADIO_IDLE;
static uint8_t lines(void) { return d890uv_mux_lines(state, route, MUX_BT_MIC); }

static uint8_t fake_radio_audio(void) { return radio_audio; }
static void fake_route(uint8_t path, bool local) { (void)local; route = path; }

// The module's side: the lines sent to it, in order
static char sent[2048];
static size_t sent_n;
static unsigned sends;

static bool fake_send(const bt_part_t *parts, uint8_t count)
{
	for (uint8_t k = 0; k < count; k++) {
		if (sent_n + parts[k].n < sizeof(sent)) {
			memcpy(sent + sent_n, parts[k].p, parts[k].n);
			sent_n += parts[k].n;
			sent[sent_n] = '\0';
		}
	}
	sends++;
	return true;
}

const bt_port_t bt_port = {
	.radio_audio = fake_radio_audio,
	.route = fake_route,
	.cmdset = &bt_cmdset_at,
	.send = fake_send,
};

static void feed(const char *s)
{
	while (*s != '\0') {
		bt_dev_byte((uint8_t)*s++);
	}
}

static void run(uint32_t ms)
{
	for (uint32_t end = now + ms; now < end; now += 10u) {
		(void)bt_dev_poll(now);
	}
}

// Every request answered until no more go out
static void settle(void)
{
	for (unsigned i = 0, quiet = 0; i < 100u && quiet < 3u; i++) {
		unsigned was = sends;
		run(100);
		quiet = sends == was ? quiet + 1u : 0u;
		if (sends != was) {
			feed("OK\r\n");
		}
	}
}

static void clear(void)
{
	sent_n = 0;
	sent[0] = '\0';
}

static const uint8_t addr[6] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB };

// The module on with a headset linked and allowed audio and PTT, of the kind the core knows it as
static uint8_t linked_as = HAL_BT_KIND_HEADSET;

static void headset(bool radio_speaker, bool radio_mic, bool by_ptt)
{
	hal_bt_config_t cfg;
	memset(&cfg, 0, sizeof(cfg));
	cfg.on = true;
	cfg.radio_speaker = radio_speaker;
	cfg.radio_mic = radio_mic;
	cfg.mic_by_ptt = by_ptt;
	now = 0;
	state = MUX_DEFAULT;
	route = BT_ROUTE_NONE;
	radio_audio = BT_RADIO_IDLE;
	bt_dev_init();
	bt_dev_hal.config(&cfg);
	feed("+READY\r\n");
	for (unsigned i = 0; i < 400u; i++) {
		hal_bt_status_t st;
		bt_dev_hal.status(&st);
		if (st.state == HAL_BT_ON) {
			break;
		}
		run(50);
		feed("OK\r\n");
	}
	feed("+CONN=0123456789AB,HF\r\n");
	CHECK(bt_dev_hal.allow(addr, HAL_BT_USE_AUDIO | HAL_BT_USE_PTT, linked_as));
	settle();
}

// Key and unkey as the board does: the switch first, then the radio's audio says so; or the route first
static void key(uint8_t tx_state)
{
	state = tx_state;
	radio_audio = BT_RADIO_TX;
}

static void unkey(void)
{
	state = MUX_DEFAULT;
	radio_audio = BT_RADIO_IDLE;
}

// Voice transmit: FM's microphone state, and DMR's, which an air mode (P25, NXDN, YSF) takes too
static const uint8_t voice[] = { MUX_TX_MIC, MUX_DMR_TX, MUX_DMR_TX };

static void test_headset_mic(void)
{
	for (unsigned i = 0; i < sizeof(voice); i++) {
		headset(false, false, false);
		CHECK(lines() == 0x0C);			// idle
		radio_audio = BT_RADIO_RX;
		run(50);
		CHECK(route == BT_ROUTE_RX && lines() == 0x1C);	// received audio to the headset
		// Keyed with the received call's route still set: the radio's microphone, exactly
		state = voice[i];
		CHECK(lines() == 0x02);
		// The key-up first, then the route
		radio_audio = BT_RADIO_TX;
		run(50);
		CHECK(route == BT_ROUTE_TX && lines() == 0x1A);
		// The carrier's end before the route's
		state = MUX_DEFAULT;
		CHECK(lines() == 0x1C);
		unkey();
		run(50);
		CHECK(route == BT_ROUTE_NONE && lines() == 0x0C);
		// The route first, then the key-up
		radio_audio = BT_RADIO_TX;
		run(50);
		CHECK(route == BT_ROUTE_TX && lines() == 0x1C);	// receive's state: PA1 as before
		state = voice[i];
		CHECK(lines() == 0x1A);
		// The route's end before the carrier's
		radio_audio = BT_RADIO_IDLE;
		run(50);
		CHECK(route == BT_ROUTE_NONE && lines() == 0x02);
		unkey();
		CHECK(lines() == 0x0C);
	}
}

static void test_tones(void)
{
	headset(false, false, false);
	key(MUX_TX_TAP);	// APRS's and FM's tones: PB9 alone, as before whatever the route
	run(50);
	CHECK(route == BT_ROUTE_TX && lines() == 0x1A);
	CHECK(lines() == (mux_states[MUX_TX_TAP] | 0x10));
	route = BT_ROUTE_NONE;
	CHECK(lines() == 0x0A);
}

static void test_radio_mic(void)
{
	static const struct {
		bool radio_speaker, radio_mic, by_ptt;
	} c[] = { { false, true, false }, { true, true, false }, { false, false, true }, { true, false, true } };
	for (unsigned i = 0; i < sizeof(c) / sizeof(c[0]); i++) {
		for (unsigned v = 0; v < sizeof(voice); v++) {
			headset(c[i].radio_speaker, c[i].radio_mic, c[i].by_ptt);
			radio_audio = BT_RADIO_RX;
			run(50);
			state = voice[v];		// the radio's PTT, the received call's route still set
			CHECK(lines() == 0x02);
			radio_audio = BT_RADIO_TX;
			run(50);
			CHECK(lines() == 0x02);
			feed("+HFREQ:1\r\n");		// the headset's button meanwhile changes nothing
			run(50);
			CHECK(lines() == 0x02);
			feed("+HFREQ:0\r\n");
		}
	}
	// By PTT, keyed by the headset's button
	for (unsigned v = 0; v < sizeof(voice); v++) {
		headset(false, false, true);
		feed("+HFREQ:1\r\n");
		run(50);
		key(voice[v]);
		run(50);
		CHECK(route == BT_ROUTE_TX && lines() == 0x1A);
	}
}

// What the module is told for a headset transmission: the audio link open, its speaker path off, its microphone path on
static void test_commands(void)
{
	headset(false, false, false);
	clear();
	run(10000);
	settle();
	clear();
	key(MUX_TX_MIC);		// from idle, the link closed
	settle();
	CHECK(strcmp(sent, "AT+AUDIO=1\r\nAT+MICEN=1\r\n") == 0);	// the speaker path already off
	unkey();
	run(10000);
	settle();
	radio_audio = BT_RADIO_RX;	// straight after a received call
	settle();
	clear();
	key(MUX_TX_MIC);
	settle();
	CHECK(strcmp(sent, "AT+SPKEN=0\r\nAT+MICEN=1\r\n") == 0);	// the link open already
}

// TEST ONLY: a device linked as headphones is transmitted from too; the user's Microphone choice still holds
static void test_headphones(void)
{
	linked_as = HAL_BT_KIND_HEADPHONES;
	headset(false, false, false);
	key(MUX_TX_MIC);
	run(50);
	CHECK(route == BT_ROUTE_TX && lines() == 0x1A);
	headset(false, true, false);
	key(MUX_TX_MIC);
	run(50);
	CHECK(route == BT_ROUTE_NONE && lines() == 0x02);
	headset(false, false, true);
	key(MUX_TX_MIC);
	run(50);
	CHECK(route == BT_ROUTE_NONE && lines() == 0x02);
	linked_as = HAL_BT_KIND_HEADSET;
}

int main(void)
{
	test_headset_mic();
	test_headphones();
	test_tones();
	test_radio_mic();
	test_commands();
	if (failures != 0) {
		printf("d890uvMuxTest: %d FAILED\n", failures);
		return 1;
	}
	printf("d890uvMuxTest: all passed\n");
	return 0;
}
