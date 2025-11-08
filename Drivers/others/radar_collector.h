#ifndef RADAR_COLLECTOR_H
#define RADAR_COLLECTOR_H

#include "stm32h7xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

// 雷达采样数
#define RADAR_SAMPLE_COUNT 10000

// 雷达采集间隔（毫秒）
#define RADAR_INTERVAL_MS 20

// 函数声明
void radar_collector_init(void);
bool radar_collector_should_collect(uint32_t last_collect_time);
bool radar_collector_collect(uint16_t *buffer, uint32_t *timestamp);

#endif // RADAR_COLLECTOR_H

