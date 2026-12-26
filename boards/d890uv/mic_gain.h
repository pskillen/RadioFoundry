// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The baseband codec's microphone gain register: a PGA in 0.5 dB codes, 0x00-0x2D (0x2E mutes), and bit 6, a 20 dB
// boost. Pure, for the host test
#ifndef MIC_GAIN_H
#define MIC_GAIN_H

#include <stdint.h>

#define MIC_PGA_MAX	0x2Du	// +22.5 dB, the PGA's top
#define MIC_BOOST	0x40u
// The levels at Mic gain 5
#define MIC_GAIN_DMR	0x0Du
#define MIC_GAIN_FM	(MIC_BOOST | 0x17u)

// level moved by offset codes (2 a dB). Only the PGA moves, and it stops at its ends: the boost stays as level has it,
// and the mute code can't come out
static inline uint8_t mic_gain_code(uint8_t level, int offset)
{
	int c = (int)(level & ~MIC_BOOST) + offset;
	c = c < 0 ? 0 : c > (int)MIC_PGA_MAX ? (int)MIC_PGA_MAX : c;
	return (uint8_t)((level & MIC_BOOST) | (unsigned)c);
}

#endif
