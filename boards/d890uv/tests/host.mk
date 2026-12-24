# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# This board's host tests, included by tests/host/Makefile and run from there. HERE is this directory, read while the
# file is included; recipes use $< (the test, first) and $^ instead, which keep the paths they were given
HERE := $(dir $(lastword $(MAKEFILE_LIST)))

# The air band's LO, tracking word and squelch value (am_plan.h)
TESTS   += d890uvAmPlanTest
d890uvAmPlanTest: $(HERE)d890uvAmPlanTest.c $(HERE)../am_plan.h $(ROOT)/drivers/rf/cal_curve/cal_curve.h
	$(CC) $(CFLAGS) -I$(dir $<).. -Wshadow -o $@ $(filter %.c,$^)

run-boards:: d890uvAmPlanTest
	./d890uvAmPlanTest

# The analog path switch's lines under a Bluetooth headset (mux_lines.h), the device layer driving the route
TESTS   += d890uvMuxTest
d890uvMuxTest: $(HERE)d890uvMuxTest.c $(HERE)../mux_lines.h $(BTDEV) $(ROOT)/drivers/bluetooth/cmd_at/bt_cmd_at.c $(wildcard $(ROOT)/drivers/bluetooth/*.h $(ROOT)/drivers/bluetooth/cmd_at/*.h)
	$(CC) $(CFLAGS) $(BTDEV_FLAGS) -DCONFIG_BT_MIC_TEST=1 -I$(dir $<).. -o $@ $< $(BTDEV) $(ROOT)/drivers/bluetooth/cmd_at/bt_cmd_at.c

run-boards:: d890uvMuxTest
	./d890uvMuxTest

# Chip 0's transmit word by mode (tx_words.h)
TESTS   += d890uvTxWordTest
d890uvTxWordTest: $(HERE)d890uvTxWordTest.c $(HERE)../tx_words.h
	$(CC) $(CFLAGS) -I$(dir $<).. -Wshadow -o $@ $<

run-boards:: d890uvTxWordTest
	./d890uvTxWordTest

# TEST ONLY: the headset microphone choices and the record of the last headset over (mic_test.h)
TESTS   += d890uvMicTest
d890uvMicTest: $(HERE)d890uvMicTest.c $(HERE)../mic_test.h $(HERE)../mux_lines.h $(ROOT)/hal/hal_mic_test.h
	$(CC) $(CFLAGS) -I$(ROOT)/hal -I$(ROOT)/drivers -I$(dir $<).. -Wshadow -o $@ $<

run-boards:: d890uvMicTest
	./d890uvMicTest
