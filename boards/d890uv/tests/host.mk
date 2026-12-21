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

# The speaker amplifier: off at volume 0 (spk_amp.h)
TESTS   += d890uvSpkAmpTest
d890uvSpkAmpTest: $(HERE)d890uvSpkAmpTest.c $(HERE)../spk_amp.h
	$(CC) $(CFLAGS) -I$(dir $<).. -Wshadow -o $@ $(filter %.c,$^)

run-boards:: d890uvSpkAmpTest
	./d890uvSpkAmpTest
