#ifndef RADAR_COLLECTOR_H
#define RADAR_COLLECTOR_H

#include "stm32h7xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

// 雷达采样数
#define RADAR_SAMPLE_COUNT 10000

// 雷达采集间隔（毫秒）
#define RADAR_INTERVAL_MS 12.5
// FMCW参数
#define PLL_FSTART 5.25e9
#define PLL_FSTOP 5.75e9
#define PLL_RAMPTIME_US 10e3
#define ADC_FSPS 1e6

// 函数声明
void radar_collector_init(void);
extern uint16_t adcbuf[2][RADAR_SAMPLE_COUNT];
extern volatile int adcbuf_Writing;
extern volatile int radar_done;
#endif // RADAR_COLLECTOR_H


