// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Chip 0's words that differ by the transmission's mode (radio_d890uv.c). Pure, for the host test
#ifndef D890UV_TX_WORDS_H
#define D890UV_TX_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#define R19_TX		0x03A5u		// the analog mode's 0x19 with bit 2 set
#define R19_FM_TX	0x0381u		// FM mode's transmit: bits 2 and 5 clear

static inline uint16_t d890uv_r19_tx(bool fm)
{
	return fm ? R19_FM_TX : R19_TX;
}

#endif
