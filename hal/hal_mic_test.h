// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// TEST ONLY (CONFIG_BT_MIC_TEST), not for release: a headset's microphone on the air. Two choices for the bench, held in
// RAM and back to their defaults after a restart, and a record of the last transmission from the headset. The board
// implements it; the Bluetooth settings show it
#ifndef HAL_MIC_TEST_H
#define HAL_MIC_TEST_H

#include <stdbool.h>
#include <stdint.h>

#define MIC_TEST_PATHS		4u	// the analog switch's lines for the headset's microphone: A, B, C, D

enum { MIC_TEST_REPLY_NONE, MIC_TEST_REPLY_OK, MIC_TEST_REPLY_ERR };
#define MIC_TEST_LINK_BEFORE	(-1)	// the audio link was reported open before the key-up
#define MIC_TEST_LINK_NEVER	(-2)	// ... not reported open during the over

typedef struct {
	bool headset;		// the headset's microphone was routed (false: no such over yet)
	uint8_t path, lines;	// the choice (0..3) and the switch's lines it gave
	uint8_t fm_word;	// FM voice: 1 old, 2 new; 0 another mode
	uint8_t audio, micen;	// MIC_TEST_REPLY_* to AT+AUDIO=1 and AT+MICEN=1
	int32_t link_ms;	// the link reported open, ms after the key-up, or MIC_TEST_LINK_*
} mic_test_over_t;

uint8_t hal_mic_test_path(void);
void hal_mic_test_set_path(uint8_t path);
bool hal_mic_test_fm_new(void);
void hal_mic_test_set_fm_new(bool on);
void hal_mic_test_last(mic_test_over_t *out);

#endif
