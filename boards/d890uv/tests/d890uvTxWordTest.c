// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Chip 0's transmit word by mode (tx_words.h)
#include <stdio.h>
#include "tx_words.h"

int main(void)
{
	if (d890uv_r19_tx(true) != 0x0381 || d890uv_r19_tx(false) != 0x03A5) {
		printf("d890uvTxWordTest: FAILED\n");
		return 1;
	}
	printf("d890uvTxWordTest: all passed\n");
	return 0;
}
