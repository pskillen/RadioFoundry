# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# AnyTone AT-D890UV feature defaults (config/features.mk lists them all). Bring-up, first stage: the screen, keys, knob,
# power, USB debug link, GPS and FM receive on chip 0, DMR on the SCT3288. RAM is plentiful (768 KB)
# What the hardware can't do, one switch per line with the reason
BOARD_UNSUPPORTED += VIBRATE	# no vibration motor
# What the hardware can do but this radio's driver or glue doesn't yet
# The SCT baseband plays the voice itself and hands the frames over for the hotspot and privacy (docs/spec/modem-sct.md)
BOARD_NOT_WRITTEN += HOTSPOT_SPLIT	# the SCT driver has no continuous base station outbound
BOARD_NOT_WRITTEN += SFR	# needs the voice frames on the MCU in calls and receive between our bursts
BOARD_NOT_WRITTEN += SFR_DUALPATH_RX	# needs SFR (above)
BOARD_NOT_WRITTEN += SFR_CWID	# needs SFR (above)
BOARD_NOT_WRITTEN += VOX	# no microphone level: the microphone reaches only the DMR baseband (hal_power_t.mic_level)
BOARD_NOT_WRITTEN += REF_TRIM	# the reference oscillator trim (hal_radio_t.ref_trim)
BOARD_NOT_WRITTEN += SPEAKER_SELECT	# the speaker microphone's own speaker path (hal_radio_t.speaker_select)
BOARD_NOT_WRITTEN += THERMAL	# no MCU die sensor (TEMP_KIND_MCU in board_t.temp) is written for this radio
BOARD_REQUIRED := FM
BOARD_FM_SPK_LEVEL := y	# narrow FM reaches the speaker louder than the baseband's voice (radio_d890uv.c fm_rx_level)
# Beeps: a tone on PB9 through the radio's tone hook (radio_d890uv.c beep_tone()). The MCU has no PCM path of its
# own: the baseband sends the microphone's PCM to the P25 voice codec (BOARD_MODEM_PCM, modem-sct.md 7.3), the codec
# on a task of its own; between transmissions the baseband plays the codec's blocks on the speaker (pcm_play_io)
BOARD_NO_PCM := y
BOARD_MODEM_PCM := y
# M17 (core/m17, docs/spec/m17.md): 4FSK 4800 Bd through the soft modem on the same MCU modulation path as P25's, and its
# voice through Codec 2 3200 on the MCU, over the modem's microphone and speaker PCM as P25's full-rate voice is
CONFIG_M17 ?= $(CONFIG_DMR)
CONFIG_M17_VOICE ?= $(CONFIG_M17)
# Voice transmit needs the codec workspace in static RAM (the encoder; m17Voice.c): the board has the RAM for it
CONFIG_M17_STATIC_CODEC ?= $(CONFIG_M17_VOICE)
# The core's storage in RadioFoundry's own NAND block ranges (d890uv.h)
CONFIG_NAND_STORAGE ?= y
# The Bluetooth module behind the option board, found by asking it at start (not every unit has it)
CONFIG_BT ?= y
BOARD_DEFAULT_OFF += BT_HOSTLINK	# Off by default: anyone paired over Bluetooth would get the debug link. Turn on in a custom build.
# dPMR (docs/spec/dpmr.md): received by the baseband's symbol ring, as NXDN at 4800 bit/s, the voice coded by the
# baseband's vocoder. It follows NXDN, which it builds on
CONFIG_DPMR ?= $(CONFIG_NXDN)
# Every language: the image with all of them uses about a fifth of the application's flash
CONFIG_LANG_IT ?= y
CONFIG_LANG_FR ?= y
CONFIG_LANG_ZH ?= y
