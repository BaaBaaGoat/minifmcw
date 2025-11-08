#ifndef DATA_LOGGER_H
#define DATA_LOGGER_H

#include "stm32h7xx_hal.h"
#include "fatfs.h"
#include "radar_collector.h"
#include <stdint.h>
#include <stdbool.h>

// TLV协议定义
#define TLV_HEADER 0x55AA
#define TLV_TYPE_MAVLINK 0x01
#define TLV_TYPE_RADAR   0x02

// 环形队列大小
#define RING_BUFFER_SIZE 65536

// 数据落盘阈值
#define MAVLINK_FLUSH_THRESHOLD 16384

// 雷达采集间隔（毫秒）
#define RADAR_INTERVAL_MS 20

// 文件保存间隔（毫秒）
#define FILE_SAVE_INTERVAL_MS 60000  // 1分钟

// 雷达采样数
#define RADAR_SAMPLE_COUNT 10000

// 环形队列结构
typedef struct {
    uint8_t buffer[RING_BUFFER_SIZE];
    volatile uint32_t write_pos;  // 写入位置（中断中修改）
    volatile uint32_t read_pos;   // 读取位置（主循环中修改）
    volatile uint32_t data_size;  // 当前数据量（原子操作）
} ring_buffer_t;

// 数据记录器结构
typedef struct {
    ring_buffer_t mavlink_queue;
    FIL current_file;
    uint32_t file_create_time;
    uint32_t last_radar_time;
    uint32_t file_count;
    bool file_open;
    uint32_t mavlink_data_size;  // 当前收集的飞控数据大小
} data_logger_t;

// 函数声明
void data_logger_init(data_logger_t *logger);
void data_logger_process(data_logger_t *logger);
void mavlink_queue_write(uint8_t *data, uint32_t len);
uint32_t mavlink_queue_read(uint8_t *buffer, uint32_t max_len);
uint32_t mavlink_queue_get_size(void);
bool write_tlv_packet(FIL *file, uint8_t type, uint32_t timestamp, uint8_t *data, uint32_t data_len);
uint32_t get_file_count(void);
bool create_new_file(data_logger_t *logger);

#endif // DATA_LOGGER_H

