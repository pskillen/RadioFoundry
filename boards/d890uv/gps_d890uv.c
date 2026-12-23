// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// AnyTone AT-D890UV GPS: the module on USART2 (PA2 TX, PA3 RX), 9600 8N1, through the platform's GPS driver (gps_uart/).
// Its supply is RF chip 1's output 6 (d890uv_gps_power, radio_d890uv.c). The set-up below goes out after the module's
// first sentence, whichever that is: a module may be set to send its position without the satellites
#include "config.h"
#include "d890uv.h"
#include "pins.h"
#include "gps_uart/gps_uart.h"

#if CONFIG_GPS	// off: the driver and its interrupt handler are left out, and the radio has no GPS

// GGA and RMC (what the position source reads), GSA and GSV too for the GPS status screen. In the two protocols the
// module may speak (it refuses the one it doesn't know): CFGMSG,class 0 (NMEA),sentence,on (Unicore: GGA 0, GSA 2,
// GSV 3, RMC 4; its satellite systems stay as they are, since setting them restarts the module), and CASIC's PCAS,
// with one fix a second and GPS alone
#if CONFIG_GPS_SKY
#define CFGMSG	"CFGMSG,0,0,1\nCFGMSG,0,2,1\nCFGMSG,0,3,1\nCFGMSG,0,4,1\n"
#define PCAS03	"PCAS03,1,0,1,1,1,0,0,0\n"
#else
#define CFGMSG	"CFGMSG,0,0,1\nCFGMSG,0,4,1\n"
#define PCAS03	"PCAS03,1,0,0,0,1,0,0,0\n"
#endif
static const gps_setup_t setup[] = {
	{ "$", CFGMSG "PCAS02,1000\n" PCAS03 "PCAS04,1\n" },
};

static const mcu_gps_cfg_t gps = {
	.uart = MCU_USART2, .irq = MCU_USART2_IRQn,
	.rx_port = PORT_OF(PIN_GPS_RX), .rx_pin = MASK_OF(PIN_GPS_RX),
	.baud = 9600,
	// The supply waits for the radio's set-up of the RF chips, and the module answers about 1 s after it comes on
	.listen_ms = 8000,
	.power = d890uv_gps_power,
	.tx_port = PORT_OF(PIN_GPS_TX), .tx_pin = MASK_OF(PIN_GPS_TX),
	.setup_n = sizeof setup / sizeof setup[0], .setup = setup,
};

void MCU_USART2_HANDLER(void)
{
	mcu_gps_irq();
}

void d890uv_gps_init(void)
{
	mcu_gps_init(&gps);
}
#endif
