#ifndef RADAR_COLLECTOR_H
#define RADAR_COLLECTOR_H

#include "stm32h7xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

// number of ADC samples per sweep (2-way)
#define RADAR_SAMPLE_COUNT  16384
#define RADAR_FRAMERATE     30U             // frame rate (Hz)

// FMCW parameters
#define PLL_FSTART          5250000000ULL   // sweep start frequency (Hz)
#define PLL_FSTOP           5750000000ULL   // sweep stop frequency (Hz)
#define ADC_FSPS            1000000U        // ADC sample rate (Hz)
#define PLL_RAMPTIME_US     (RADAR_SAMPLE_COUNT * 1000000ULL / ADC_FSPS / 2)  // one-way sweep time (us)

// functions
void radar_collector_init(void);
extern uint16_t adcbuf[2][RADAR_SAMPLE_COUNT];
extern volatile int adcbuf_Writing;
extern volatile int radar_done;
#endif // RADAR_COLLECTOR_H
