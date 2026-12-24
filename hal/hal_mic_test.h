// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// TEST ONLY (CONFIG_BT_MIC_TEST), not for release: a headset's microphone on the air. Choices for the bench, held in
// RAM and back to their defaults after a restart, and a record of the last transmission a PTT started. The board
// implements it; the Bluetooth settings show it
#ifndef HAL_MIC_TEST_H
#define HAL_MIC_TEST_H

#include <stdbool.h>
#include <stdint.h>

#define MIC_TEST_PATHS		4u	// the analog switch's lines for the headset's microphone: A, B, C, D
#define MIC_TEST_MUTES		3u	// the microphone muted at an FM key-up: off (the default), 100 ms, 250 ms

enum { MIC_TEST_REPLY_NONE, MIC_TEST_REPLY_OK, MIC_TEST_REPLY_ERR };
#define MIC_TEST_LINK_BEFORE	(-1)	// the audio link was reported open before the key-up
#define MIC_TEST_LINK_NEVER	(-2)	// ... not reported open during the over

#define MIC_TEST_ROUTE_NONE	(-1)	// no such change of route during the over

typedef struct {
	bool over;		// an over a PTT started has been recorded
	uint8_t path, lines;	// the choice (0..3) and the switch's lines: the headset's once it was routed
	uint8_t audio, micen;	// MIC_TEST_REPLY_* to AT+AUDIO=1 and AT+MICEN=1
	int32_t link_ms;	// the link reported open, ms after the key-up, or MIC_TEST_LINK_*
	int32_t route_on_ms;	// the headset's microphone routed, ms after the key-up; NONE: the radio's all along
	int32_t route_off_ms;	// ... and no longer, the over still running; NONE: to the end
	// The last audio link the module reported, over or none: its profile word or name (cut), empty none yet, and the
	// class of device a scan gave that address, empty none
	char word[9], cod[7];
} mic_test_over_t;

uint8_t hal_mic_test_path(void);
void hal_mic_test_set_path(uint8_t path);
uint8_t hal_mic_test_mute(void);
void hal_mic_test_set_mute(uint8_t mute);
void hal_mic_test_last(mic_test_over_t *out);

#endif
