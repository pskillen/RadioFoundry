// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// TEST ONLY (CONFIG_FM_SPK_TEST), not for release: narrow FM's speaker level for the bench, held in RAM and 0 again
// after a restart. The board implements it; the Sound settings show it
#ifndef HAL_FM_SPK_TEST_H
#define HAL_FM_SPK_TEST_H

#include <stdint.h>

#define FM_SPK_TEST_STEPS	3u	// 0 the default, then lower and lowest

uint8_t hal_fm_spk_test(void);
void hal_fm_spk_test_set(uint8_t step);

#endif
