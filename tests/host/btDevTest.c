// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Bluetooth device layer (drivers/bluetooth/bt_dev.c) over a command set and a fake transport, run as the board's
// key scan runs it, with the AT+ command set: the speaker mic's hello answered in its tunnel, the host stream's chunk and
// its trailer
#include <stdio.h>
#include <string.h>
#include "bluetooth/bt_dev.h"
#include "bluetooth/cmd_at/bt_cmd_at.h"
#include "hal_time.h"

#define NAME	"btDevTest"

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static uint32_t now;
static uint8_t out[4096];
static size_t out_n;
static unsigned sends;

uint32_t hal_millis(void)
{
	return now;
}

void hal_delay_ms(uint32_t ms)
{
	now += ms;
}

static bool fake_send(const bt_part_t *parts, uint8_t count)
{
	CHECK(count >= 1u && count <= BT_PARTS_MAX);
	for (uint8_t k = 0; k < count; k++) {
		CHECK(parts[k].n != 0u);
		if (out_n + parts[k].n <= sizeof(out)) {
			memcpy(out + out_n, parts[k].p, parts[k].n);
			out_n += parts[k].n;
		}
	}
	sends++;
	return true;
}

static bool fake_supply(bool on)
{
	(void)on;
	return true;
}

// One task here: the lock between tasks counts its depth, which must be back to 0 after every call
static int task_depth;
void bt_dev_task_lock(void) { task_depth++; }
void bt_dev_task_unlock(void) { task_depth--; }

// The radio's side of the audio path: what the board is told, and what the radio does
static uint8_t radio_audio = BT_RADIO_IDLE, route_path;
static bool route_local;
static unsigned routes;
static uint8_t fake_radio_audio(void) { return radio_audio; }
static void fake_route(uint8_t path, bool local)
{
	route_path = path;
	route_local = local;
	routes++;
}

const bt_port_t bt_port = {
	.radio_audio = fake_radio_audio,
	.route = fake_route,
	.cmdset = &bt_cmdset_at,
	.send = fake_send,
	.supply = fake_supply,
};

static void feed_n(const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		bt_dev_byte(p[i]);
	}
}

static void feed(const char *s)
{
	feed_n((const uint8_t *)s, strlen(s));
}

// 10 ms key scans
static void run(uint32_t ms)
{
	for (uint32_t end = now + ms; now < end; now += 10u) {
		(void)bt_dev_poll(now);
	}
}

static void clear(void)
{
	out_n = 0;
	sends = 0;
}

// Answer the request lines the radio sends (none may be out while a data send waits), until it sends no more
static void settle(void)
{
	for (unsigned i = 0; i < 20u; i++) {
		unsigned was = sends;
		run(20);
		if (sends == was) {
			return;
		}
		feed("OK\r\n");
	}
}

// Where s (n bytes) sits in what was sent, -1 nowhere
static long sent_at(const void *s, size_t n)
{
	for (size_t i = 0; n <= out_n && i + n <= out_n; i++) {
		if (memcmp(out + i, s, n) == 0) {
			return (long)i;
		}
	}
	return -1;
}

static long sent_text(const char *s)
{
	return sent_at(s, strlen(s));
}

static uint8_t hal_state(void)
{
	hal_bt_status_t st;
	bt_dev_hal.status(&st);
	return st.state;
}

static void host_link_on(void)
{
	hal_bt_config_t c;
	memset(&c, 0, sizeof(c));
	c.on = true;
	c.host_link = true;
	c.mic_gain = HAL_BT_GAIN_DEFAULT;
	c.spk_gain = HAL_BT_GAIN_DEFAULT;
	bt_dev_hal.config(&c);
}

// On: the module answered and its set-up ran out
static void at_on(void)
{
	now = 0;
	bt_dev_init();
	host_link_on();
	feed("+READY\r\n");
	for (unsigned i = 0; i < 400u && hal_state() != HAL_BT_ON; i++) {
		run(50);
		feed("OK\r\n");
	}
	CHECK(hal_state() == HAL_BT_ON);
	CHECK(bt_dev_hal.lacks() == 0u);
}

// The hello in the speaker mic's tunnel: the answer in tunnel 01, as one send
static void test_at_hello(void)
{
	at_on();
	run(1000);
	clear();
	feed("+ADATA:01,7\r\n+BT MIC");
	run(20);
	CHECK(sent_text("AT+ADATA=01,009\r\n+RADIO OK\r\n") == 0 && sends == 1);
}

// A speaker mic's answer ends in CR LF: the module passes a payload on only once that comes
static void test_at_mic_answer(void)
{
	static const uint8_t open[] = "+ADATA:00,016\r\n\x01" "ANY-UV COM MODE\r\n";
	at_on();
	feed("+CONN:3C8DB2101B00,AG\r\n");
	run(1000);
	clear();
	feed_n(open, sizeof(open) - 1u);
	run(1000);
	long at = sent_text("AT+ADATA=01,");
	CHECK(at >= 0 && out_n >= 2u && out[out_n - 2u] == '\r' && out[out_n - 1u] == '\n');
}

// The host stream: the chunk in the tunnel the last payload came in, CR LF after, the next after the module's answer
static void test_at_stream(void)
{
	at_on();
	feed("+CONN=0123456789AB,SPP\r\n");
	CHECK(bt_dev_hal.allow((const uint8_t *)"\x01\x23\x45\x67\x89\xAB", HAL_BT_USE_ALL, HAL_BT_KIND_PHONE));
	feed("+ADATA:00,2\r\nhi");
	uint8_t got[4];
	CHECK(bt_dev_hal.stream->read(got, sizeof(got)) == 2u && memcmp(got, "hi", 2) == 0);
	settle();
	clear();
	CHECK(bt_dev_hal.stream->write((const uint8_t *)"abc", 3) == 3u);
	run(20);
	CHECK(sent_text("AT+ADATA=00,003\r\nabc\r\n") == 0 && sends == 1);
	feed("OK\r\n");	// the module's answer frees the chunk (a writer waits for that: one thread here)
	settle();
	clear();
	CHECK(bt_dev_hal.stream->write((const uint8_t *)"d", 1) == 1u);
	run(20);
	CHECK(sent_text("AT+ADATA=00,001\r\nd\r\n") == 0 && sends == 1);
	// ERR to a send: the rest of the write is dropped, counted refused
	feed("ERR\r\n");
	run(10);
	bt_diag_t d;
	bt_dev_diag(&d);
	CHECK(d.chunks == 2u && d.refused == 1u);
	// The SPP link stays the host's through the refusal, until BT_DATA_GONE_MS without a payload
	CHECK(bt_dev_hal.stream->connected());
	settle();
	run(11000);
	CHECK(!bt_dev_hal.stream->connected());
	feed("+ADATA:00,1\r\nz");
	run(10);
	CHECK(bt_dev_hal.stream->connected());
}

// A request line and a data send are never out together: the module's OK or ERR carries no tag, and an ERR meant for
// the request line must not end the data link
static void test_at_request_then_data(void)
{
	at_on();
	feed("+CONN=0123456789AB,SPP\r\n");
	CHECK(bt_dev_hal.allow((const uint8_t *)"\x01\x23\x45\x67\x89\xAB", HAL_BT_USE_ALL, HAL_BT_KIND_PHONE));
	feed("+ADATA:00,2\r\nhi");
	settle();
	clear();
	CHECK(bt_dev_hal.set_name("Radio"));
	run(10);
	CHECK(sent_text("AT+") == 0 && sends == 1);	// the request line, no answer yet
	CHECK(bt_dev_hal.stream->write((const uint8_t *)"abc", 3) == 3u);
	run(20);
	CHECK(sends == 1);				// the chunk waits for the request's answer
	feed("ERR\r\n");				// the module refuses the request line
	for (unsigned i = 0; i < 20u && sent_text("AT+ADATA=") < 0; i++) {
		run(20);
		if (sent_text("AT+ADATA=") < 0) {
			feed("OK\r\n");		// the request lines queued behind it
		}
	}
	CHECK(sent_text("AT+ADATA=00,003\r\nabc\r\n") > 0);
	feed("OK\r\n");
	run(10);
	bt_diag_t d;
	bt_dev_diag(&d);
	CHECK(d.refused == 0u);
}

// A data send whose answer is lost holds the request lines back BT_SEND_WAIT_MS at most
static void test_at_lost_answer(void)
{
	at_on();
	feed("+CONN=0123456789AB,SPP\r\n");
	CHECK(bt_dev_hal.allow((const uint8_t *)"\x01\x23\x45\x67\x89\xAB", HAL_BT_USE_ALL, HAL_BT_KIND_PHONE));
	feed("+ADATA:00,2\r\nhi");
	settle();
	clear();
	CHECK(bt_dev_hal.stream->write((const uint8_t *)"x", 1) == 1u);
	run(20);
	CHECK(sent_text("AT+ADATA=00,001\r\nx\r\n") == 0);
	CHECK(bt_dev_hal.set_name("Radio"));
	run(500);
	CHECK(sent_text("AT+LENAME=") > 0);
}

// The debug link's AT line goes through the same gate: the chunk waits for its answer
static void test_at_raw_then_data(void)
{
	at_on();
	feed("+CONN=0123456789AB,SPP\r\n");
	CHECK(bt_dev_hal.allow((const uint8_t *)"\x01\x23\x45\x67\x89\xAB", HAL_BT_USE_ALL, HAL_BT_KIND_PHONE));
	feed("+ADATA:00,2\r\nhi");
	settle();
	clear();
	CHECK(bt_dev_hal.at("AT+VER"));
	run(10);
	CHECK(sent_text("AT+VER") == 0 && sends == 1);
	CHECK(bt_dev_hal.stream->write((const uint8_t *)"abc", 3) == 3u);
	run(20);
	CHECK(sends == 1);
	feed("ERR\r\n");
	for (unsigned i = 0; i < 20u && sent_text("AT+ADATA=") < 0; i++) {
		run(20);
		if (sent_text("AT+ADATA=") < 0) {
			feed("OK\r\n");
		}
	}
	CHECK(sent_text("AT+ADATA=00,003\r\nabc\r\n") > 0);
	feed("OK\r\n");
	run(10);
	bt_diag_t d;
	bt_dev_diag(&d);
	CHECK(d.refused == 0u);
}

// Which speaker and microphone a linked headset's audio uses: each choice of the settings, receiving and transmitting.
// The headset's button and the radio's PTT key alike (radio_audio doesn't say which)
static void test_audio_choice(void)
{
	static const struct {
		bool local, radio_spk, radio_mic;
		uint8_t rx, tx;		// BT_ROUTE_*
	} c[] = {
		{ false, false, false, BT_ROUTE_RX, BT_ROUTE_TX },
		{ true, false, false, BT_ROUTE_RX, BT_ROUTE_TX },	// both speakers
		{ false, false, true, BT_ROUTE_RX, BT_ROUTE_NONE },	// headset speaker, radio microphone
		{ false, true, false, BT_ROUTE_NONE, BT_ROUTE_TX },	// radio speaker, headset microphone
		{ false, true, true, BT_ROUTE_NONE, BT_ROUTE_NONE },
	};
	at_on();
	feed("+SCAN:0123456789AB,240404,-065,\"Headset X\"\r\n");	// its class says headset
	feed("+CONN=0123456789AB,HF\r\n");
	static const uint8_t addr[6] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB };
	hal_bt_config_t cfg;
	memset(&cfg, 0, sizeof(cfg));
	cfg.on = true;
	for (unsigned i = 0; i < sizeof(c) / sizeof(c[0]); i++) {
		cfg.local_speaker = c[i].local;
		cfg.radio_speaker = c[i].radio_spk;
		cfg.radio_mic = c[i].radio_mic;
		bt_dev_hal.config(&cfg);
		// Nothing for a device the user didn't allow
		CHECK(bt_dev_hal.allow(addr, 0, HAL_BT_KIND_HEADSET));
		radio_audio = BT_RADIO_RX;
		run(50);
		CHECK(route_path == BT_ROUTE_NONE);
		CHECK(bt_dev_hal.allow(addr, HAL_BT_USE_AUDIO, HAL_BT_KIND_HEADSET));
		run(50);
		CHECK(route_path == c[i].rx && (c[i].rx == BT_ROUTE_NONE || route_local == c[i].local));
		radio_audio = BT_RADIO_TX;
		run(50);
		CHECK(route_path == c[i].tx);
		radio_audio = BT_RADIO_IDLE;
		run(50);
		CHECK(route_path == BT_ROUTE_NONE);
	}
	// By PTT: the PTT that starts the transmission decides for all of it
	memset(&cfg, 0, sizeof(cfg));
	cfg.on = true;
	cfg.mic_by_ptt = true;
	bt_dev_hal.config(&cfg);
	CHECK(bt_dev_hal.allow(addr, HAL_BT_USE_AUDIO | HAL_BT_USE_PTT, HAL_BT_KIND_HEADSET));
	radio_audio = BT_RADIO_TX;		// the radio's PTT
	run(50);
	CHECK(route_path == BT_ROUTE_NONE);
	feed("+HFREQ:1\r\n");			// the headset's button pressed meanwhile changes nothing
	run(50);
	CHECK(route_path == BT_ROUTE_NONE);
	radio_audio = BT_RADIO_IDLE;		// the button still held keys the next one
	run(50);
	radio_audio = BT_RADIO_TX;
	run(50);
	CHECK(route_path == BT_ROUTE_TX);
	feed("+HFREQ:0\r\n");
	run(50);
	CHECK(route_path == BT_ROUTE_TX);
	radio_audio = BT_RADIO_IDLE;
	run(50);
	// A choice changed while a call plays takes effect at once, once
	memset(&cfg, 0, sizeof(cfg));
	cfg.on = true;
	bt_dev_hal.config(&cfg);
	radio_audio = BT_RADIO_RX;
	run(50);
	CHECK(route_path == BT_ROUTE_RX && !route_local);
	unsigned n = routes;
	cfg.local_speaker = true;
	bt_dev_hal.config(&cfg);
	run(50);
	CHECK(route_path == BT_ROUTE_RX && route_local && routes == n + 1u);
	cfg.radio_speaker = true;
	cfg.local_speaker = false;
	bt_dev_hal.config(&cfg);
	run(50);
	CHECK(route_path == BT_ROUTE_NONE);
	radio_audio = BT_RADIO_IDLE;
}

static uint8_t linked_kind(void)
{
	hal_bt_peer_t p;
	return bt_dev_hal.peers(HAL_BT_LINKED, 0, &p, 1) == 1u ? p.kind : 0xFFu;
}

// A paired headset the module links again by itself: no scan since the start, and the line names only its profile. Its
// kind comes from the paired list with what it may do, so it gets the audio
static void test_audio_relinked(void)
{
	static const uint8_t addr[6] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB };
	at_on();
	feed("+CONN=0123456789AB,HF\r\n");
	CHECK(linked_kind() == HAL_BT_KIND_OTHER);
	radio_audio = BT_RADIO_RX;
	run(50);
	CHECK(route_path == BT_ROUTE_NONE);
	CHECK(bt_dev_hal.allow(addr, HAL_BT_USE_AUDIO, HAL_BT_KIND_HEADSET));
	run(50);
	CHECK(linked_kind() == HAL_BT_KIND_HEADSET && route_path == BT_ROUTE_RX);
	radio_audio = BT_RADIO_TX;
	run(50);
	CHECK(route_path == BT_ROUTE_TX);
	radio_audio = BT_RADIO_IDLE;
	run(50);
	// A kind known from the link stays
	CHECK(bt_dev_hal.allow(addr, HAL_BT_USE_AUDIO, HAL_BT_KIND_HEADPHONES) && linked_kind() == HAL_BT_KIND_HEADSET);
	// A speaker mic's is not taken: its data link tells it, and the core links it whole until then
	feed("+DISC=0123456789AB\r\n+CONN=0123456789AB,HF\r\n");
	CHECK(bt_dev_hal.allow(addr, HAL_BT_USE_AUDIO, HAL_BT_KIND_MIC) && linked_kind() == HAL_BT_KIND_OTHER);
	// ... but it gets the audio it is allowed meanwhile: a device of that class may never send a payload
	radio_audio = BT_RADIO_RX;
	run(50);
	CHECK(route_path == BT_ROUTE_RX);
	radio_audio = BT_RADIO_TX;
	run(50);
	CHECK(route_path == BT_ROUTE_TX);
	radio_audio = BT_RADIO_IDLE;
	run(50);
}

// A headset linked after a speaker mic left is not taken for the mic, with a PTT button linked all along
static void test_mic_then_headset(void)
{
	static const uint8_t open[] = "+ADATA:00,016\r\n\x01" "ANY-UV COM MODE\r\n";
	at_on();
	feed("+CONN=0A0B0C0D0E0F,PTT\r\n");
	feed("+CONN:3C8DB2101B00,AG\r\n");
	feed_n(open, sizeof(open) - 1u);
	hal_bt_peer_t p;
	CHECK(bt_dev_hal.peers(HAL_BT_LINKED, 1, &p, 1) == 1u && p.kind == HAL_BT_KIND_MIC);
	feed("+DISC:3C8DB2101B00\r\n");
	feed("+CONN=0123456789AB,HF\r\n");
	CHECK(bt_dev_hal.peers(HAL_BT_LINKED, 1, &p, 1) == 1u && p.addr[5] == 0xABu && p.kind == HAL_BT_KIND_OTHER);
}

// Bluetooth goes off, or the module restarts, while the headset plays: the radio's speaker is given back at once
static void test_audio_given_back(void)
{
	static const uint8_t addr[6] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB };
	for (unsigned restart = 0; restart < 2u; restart++) {
		at_on();
		feed("+CONN=0123456789AB,HF\r\n");
		CHECK(bt_dev_hal.allow(addr, HAL_BT_USE_AUDIO, HAL_BT_KIND_HEADSET));
		radio_audio = BT_RADIO_RX;
		run(50);
		CHECK(route_path == BT_ROUTE_RX);
		if (restart != 0u) {
			feed("+READY\r\n");
		} else {
			hal_bt_config_t c;
			memset(&c, 0, sizeof(c));
			bt_dev_hal.config(&c);
		}
		run(50);
		CHECK(hal_state() != HAL_BT_ON && route_path == BT_ROUTE_NONE);
		radio_audio = BT_RADIO_IDLE;
	}
}

int main(void)
{
	test_audio_choice();
	test_audio_relinked();
	test_audio_given_back();
	test_mic_then_headset();
	test_at_hello();
	test_at_mic_answer();
	test_at_stream();
	test_at_request_then_data();
	test_at_lost_answer();
	test_at_raw_then_data();
	CHECK(task_depth == 0);
	if (failures != 0) {
		printf("# " NAME " FAILED: %d\n", failures);
		return 1;
	}
	printf("# " NAME " PASSED\n");
	return 0;
}
