// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Run the board's mode switch with a beep completion injected immediately after the RF table writes register 0x47.
#include <assert.h>
#include <stdio.h>
#include "platform.h"
#include "dm32.h"

static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t s) { (void)s; }
static uint32_t dac;
#define hrc_irq_save irq_save
#define hrc_irq_restore irq_restore
#undef DAC_DATA_B
#define DAC_DATA_B dac
#include "../../dm32/radio_dm32.c"

static uint16_t af, adc, bandwidth;
static uint32_t regs[C7_RF_MODE / 4u + 1u];
static bool end_beep, amplifier;
static bool lna_uhf, tx_last, tx_listening;	// tx_last: no burst left to send (hrc7000DmrTest has the engine's)

void fd6818_set_mode(fd6818_t *dev, fd6818_mode_t next)
{
	uint16_t table_af = next == FD6818_MODE_DMR ? 0x6943 : 0x6042;
	af = table_af;
	if (end_beep) {
		assert(pcm_on);
		speaker_pcm(false);
		assert(af == table_af);
	}
}

void fd6818_set_bandwidth(fd6818_t *dev, uint16_t word) { bandwidth = word; }
void fd6818_af_mute(fd6818_t *dev, bool mute) { af = mute ? 0x6042 : 0x6142; }
void fd6818_write(fd6818_t *dev, uint8_t reg, uint16_t val)
{
	if (rf_b && reg == FD_REG_RX_GATE) {
		assert(val == FD_RX_GATE_OPEN || val == FD_RX_GATE_CLOSED);
		return;
	}
	assert(reg == 0x48 || (rf_b && (reg == FD_REG_CSS_A || reg == FD_REG_CSS_B)));
}
void fd6818_rx_sleep(fd6818_t *dev, bool sleep, fd6818_mode_t m) {}
void hrc7000_fm_idle(hrc7000_t *d) {}
void hrc7000_dmr_enter(hrc7000_t *d, uint32_t bias, uint8_t gain) {}
void hrc7000_audio_bits(hrc7000_t *d, uint32_t set, uint32_t clear) {}
void hrc_audio_pcm_ring(hrc7000_t *d, bool on) {}
void hrc_pin_write(uint8_t pin, bool level)
{
	if (pin == PIN_AMP_EN) {
		amplifier = level;
	} else if (pin == PIN_UHF_LNA) {
		lna_uhf = level;
	}
}
void fd6818_dmr_burst_at(fd6818_t *dev, bool tx, uint16_t bw, uint32_t hz) {}
void fd6818_tx_audio(fd6818_t *dev, bool on) {}
bool hrc_dmr_tx_last_out(void) { return tx_last; }
bool hrc_dmr_tx_listening(void) { return tx_listening; }
void hrc_dac_b_power(bool on) {}
void hrc_dmr_enter(void) {}
void hrc_dmr_leave(void) {}
void hrc_rfburst_disarm(void) {}
bool hrc_rfburst_armed(void) { return false; }
uint8_t bf_cal_tx_center(void) { return 128; }
uint16_t bf_cal_modcal(uint32_t hz) { return 0; }

void hrc_adc_init(void) {}
void hrc_pin_in(uint8_t pin) {}
void hrc_pin_out(uint8_t pin, bool on) {}
uint32_t hal_millis(void) { return 0; }
uint16_t hrc_adc_read(uint8_t ch) { assert(ch == KNOB_ADC_CH); return adc; }

static void test_mode_change(void)
{
	modem.regs = regs;
	regs[C7_RF_MODE / 4u] = HRC7000_RF_MODE_DEFAULT;
	fd.bus = &fd_bus.bus;
	rx_audio = true;
	set_mode(RADIO_MODE_DMR);
	assert((regs[C7_RF_MODE / 4u] & C7_RF_MODE_AF_GAIN) == C7_AF_GAIN_A);
	set_mode(RADIO_MODE_FM);
	assert(regs[C7_RF_MODE / 4u] == HRC7000_RF_MODE_DEFAULT);
	rf_b = true;	// the newer section keeps its start-up gain
	speaker_pcm(true);
	assert(af == 0x6042);
	end_beep = true;
	set_mode(RADIO_MODE_DMR);
	end_beep = false;
	assert(!pcm_on && af == 0x6943);
	assert(regs[C7_RF_MODE / 4u] == HRC7000_RF_MODE_DEFAULT);
	speaker_pcm(true);
	speaker_pcm(false);
	assert(af == 0x6943);
	speaker_pcm(true);
	end_beep = true;
	set_mode(RADIO_MODE_FM);
	end_beep = false;
	assert(!pcm_on && af == 0x6042);
	speaker_pcm(true);
	speaker_pcm(false);
	assert(af == 0x6142);
}

static void test_aprs_receive_mute(void)
{
	for (unsigned muted = 0; muted < 2; muted++) {
		vol_muted = muted;
		audio(true);
		assert(amplifier == !muted);
		aprs_listen_route(true);
		assert(amplifier == !muted && af == 0x6142);
		aprs_listen_route(false);
		assert(amplifier == !muted && af == 0x6142);
	}
	audio(false);
	aprs_listen_route(true);
	assert(!amplifier && af == 0x6142);
	aprs_listen_route(false);
	assert(!amplifier && af == 0x6042);
}

static void test_receive_filter(void)
{
	static const fd6818_variant_t setup_b = { .bw_dmr = 0x3048 };
	static const fd6818_variant_t setup_a = { .bw_dmr = 0x4048 };
	static const air_profile_t p25 = { .shape = AIR_SHAPE_C4FM, .sym_rate = 4800 };
	static const air_profile_t nxdn = { .shape = AIR_SHAPE_RRC, .sym_rate = 4800 };
	static const air_profile_t phase2 = { .shape = AIR_SHAPE_HDQPSK, .sym_rate = 6000 };

	rf_b = true;
	fd.variant = &setup_b;
	set_mode(RADIO_MODE_DMR);
	have_rx = true;
	assert(digital_rx_bw() == 0x3048);
	dmr_board.rx_profile(&p25);
	assert(bandwidth == 0x3028 && digital_rx_bw() == bandwidth);
	dmr_board.rx_profile(NULL);
	assert(bandwidth == 0x3048 && digital_rx_bw() == bandwidth);
	dmr_board.rx_profile(&nxdn);
	assert(bandwidth == 0x3048);
	dmr_board.rx_profile(NULL);
	dmr_board.rx_profile(&phase2);
	assert(bandwidth == 0x3048);
	dmr_board.rx_profile(NULL);

	// A session closing while suspended in FM must leave the FM filter alone.
	dmr_board.rx_profile(&p25);
	set_mode(RADIO_MODE_FM);
	have_rx = true;
	bandwidth = 0;
	dmr_board.rx_profile(NULL);
	assert(bandwidth == 0 && digital_rx_bw() == 0x3048);

	rf_b = false;
	fd.variant = &setup_a;
	set_mode(RADIO_MODE_DMR);
	have_rx = true;
	dmr_board.rx_profile(&p25);
	assert(bandwidth == 0 && digital_rx_bw() == 0x4048);
	dmr_board.rx_profile(NULL);
}

static void test_volume_knob(void)
{
	// Endpoints, calibration knots, interpolation on both slopes, and saturation above the last knot.
	static const struct { uint16_t raw; int percent; } points[] = {
		{ 0, 0 }, { 29, 12 }, { 43, 18 }, { 57, 25 }, { 86, 37 }, { 114, 50 }, { 178, 56 },
		{ 243, 62 }, { 387, 75 }, { 459, 81 }, { 532, 87 }, { 671, 99 }, { 672, 100 }, { 1023, 100 },
	};
	for (unsigned i = 0; i < sizeof(points) / sizeof(points[0]); i++) {
		adc = points[i].raw;
		assert(board_power.volume() == points[i].percent);
	}
	int previous = 0;
	for (adc = 0; adc <= 1023; adc++) {
		int now = board_power.volume();
		assert(now >= previous && now <= previous + 1 && now <= 100);
		previous = now;
	}
}

static void no_wait(uint32_t us) { (void)us; }

static bool begin_in_done;	// the stack starts its next transmission from the modem's TX done

static void tx_done(void)
{
	if (dmr_board.tx_done != NULL) {
		dmr_board.tx_done();
	}
	tx_last = !begin_in_done;
}

// The engine goes idle in the burst's TX off, while the RF task sleeps in it
static void done_in_wait(uint32_t us)
{
	(void)us;
	tx_last = true;
	tx_done();
}

// The LNA between a keyed transmission's bursts and at its end (hardware-dm32.md 8.5). A simplex hotspot stays keyed
// between its transmissions, so no rx_tune comes at their end
static void test_burst_lna(void)
{
	static const fd6818_variant_t setup = { .bw_dmr = 0x4048 };
	fd.variant = &setup;
	rx_hz = tx_hz = 438800000;
	dmr_r40 = 0;
	dmr_keyed = true;
	tx_last = false;
	lna(rx_hz, true);

	burst_on(no_wait, no_wait);
	assert(!lna_uhf);
	burst_off(no_wait);
	assert(!lna_uhf);	// between the bursts of a transmission that doesn't listen
	tx_listening = true;
	burst_on(no_wait, no_wait);
	assert(!lna_uhf);
	burst_off(no_wait);
	assert(lna_uhf);	// ... and of one that does
	tx_listening = false;

	// The last burst's TX off, the engine still draining: on at once, not at the TX done a slot later
	burst_on(no_wait, no_wait);
	tx_last = true;
	burst_off(no_wait);
	assert(lna_uhf);
	tx_done();
	assert(lna_uhf);

	// An end not known at the burst's TX off (an abort, a stall)
	tx_last = false;
	burst_on(no_wait, no_wait);
	burst_off(no_wait);
	assert(!lna_uhf);
	tx_last = true;
	tx_done();
	assert(lna_uhf);

	// TX done while the burst is still on: the LNA waits for its TX off, and comes on there even when the next
	// transmission has begun by then (it may need the repeater's slots before its first burst)
	for (unsigned again = 0; again < 2; again++) {
		tx_last = false;
		burst_on(no_wait, no_wait);
		begin_in_done = again;
		done_in_wait(0);
		assert(!lna_uhf);
		burst_off(no_wait);
		assert(lna_uhf);
	}
	begin_in_done = false;
	burst_on(no_wait, no_wait);
	burst_off(no_wait);
	assert(!lna_uhf);	// the next transmission's own bursts: off again

	// Not keyed: the LNA is the receiver's and the FM transmitter's
	dmr_keyed = false;
	tx_last = true;
	tx_done();
	assert(!lna_uhf);
}

int main(void)
{
	test_mode_change();
	test_aprs_receive_mute();
	test_volume_knob();
	test_receive_filter();
	test_burst_lna();
	puts("receiveControlTest: mode change, APRS receive mute, volume knob, receive filter and burst LNA passed");
	return 0;
}
