#include "data_logger.h"
#include "main.h"
#include "bsp_driver_sd.h"
#include <string.h>
#include <stdio.h>

// 全局环形队列实例
static ring_buffer_t g_mavlink_queue = {0};

// 外部变量
extern UART_HandleTypeDef huart2;

// CRC16-CCITT计算函数（多项式0x1021，初始值0xFFFF）
static uint16_t calculate_crc16(uint8_t *data, uint32_t len)
{
    uint16_t crc = 0xFFFF;
    uint32_t i;
    
    for (i = 0; i < len; i++)
    {
        crc ^= (uint16_t)(data[i] << 8);
        for (uint8_t j = 0; j < 8; j++)
        {
            if (crc & 0x8000)
            {
                crc = (crc << 1) ^ 0x1021;
            }
            else
            {
                crc = crc << 1;
            }
        }
    }
    
    return crc;
}

// 写入TLV数据包到文件（优化版本：一次性写入整个TLV包，减少多次小写入）
// 返回: true表示成功，false表示失败
bool write_tlv_packet(FIL *file, uint8_t type, uint32_t timestamp, uint8_t *data, uint32_t data_len)
{
    FRESULT res;
    UINT bw;
    
    // 使用静态缓冲区，确保对齐（32字节对齐用于DMA缓存维护）
    // 使用__attribute__((aligned(32)))确保32字节对齐
    // 帧头(2) + 类型(1) + 时间戳(4) + 长度(4) + 数据(最大65536) + 校验码(2)
    static uint8_t tlv_buffer[13 + 65536] __attribute__((aligned(32)));
    uint32_t pos = 0;
    
    // 检查数据长度是否超出缓冲区
    if (data_len > 65536)
    {
        return false;
    }
    
    // 组装TLV数据包到缓冲区
    // 帧头
    uint16_t header = TLV_HEADER;
    memcpy(&tlv_buffer[pos], &header, 2);
    pos += 2;
    
    // 数据类型
    tlv_buffer[pos++] = type;
    
    // 时间戳（4字节，小端序）
    memcpy(&tlv_buffer[pos], &timestamp, 4);
    pos += 4;
    
    // 数据长度（4字节，小端序）
    memcpy(&tlv_buffer[pos], &data_len, 4);
    pos += 4;
    
    // 数据内容
    if (data_len > 0 && data != NULL)
    {
        memcpy(&tlv_buffer[pos], data, data_len);
        pos += data_len;
    }
    
    // 计算校验码（对帧头到数据内容的所有字节计算CRC16）
    uint16_t crc = calculate_crc16(tlv_buffer, pos);
    
    // 添加校验码（2字节，小端序）
    memcpy(&tlv_buffer[pos], &crc, 2);
    pos += 2;
    
    // 一次性写入整个TLV包（减少多次小写入，提高可靠性）
    res = f_write(file, tlv_buffer, pos, &bw);
    if (res != FR_OK || bw != pos)
    {
        return false;
    }
    
    return true;
}

// 从环形队列读取数据
uint32_t mavlink_queue_read(uint8_t *buffer, uint32_t max_len)
{
    uint32_t read_size = 0;
    uint32_t data_size;
    uint32_t read_pos;
    
    // 原子操作读取数据大小和读取位置
    __disable_irq();
    data_size = g_mavlink_queue.data_size;
    read_pos = g_mavlink_queue.read_pos;
    __enable_irq();
    
    if (data_size == 0 || max_len == 0)
    {
        return 0;
    }
    
    // 计算可读取的数据量
    read_size = (data_size < max_len) ? data_size : max_len;
    
    // 检查是否需要分两次读取（跨边界）
    uint32_t available_to_end = RING_BUFFER_SIZE - read_pos;
    
    if (read_size <= available_to_end)
    {
        // 一次读取完成
        memcpy(buffer, &g_mavlink_queue.buffer[read_pos], read_size);
        read_pos = (read_pos + read_size) % RING_BUFFER_SIZE;
    }
    else
    {
        // 需要分两次读取
        memcpy(buffer, &g_mavlink_queue.buffer[read_pos], available_to_end);
        memcpy(&buffer[available_to_end], &g_mavlink_queue.buffer[0], read_size - available_to_end);
        read_pos = read_size - available_to_end;
    }
    
    // 原子操作更新读取位置和数据大小
    __disable_irq();
    g_mavlink_queue.read_pos = read_pos;
    g_mavlink_queue.data_size -= read_size;
    __enable_irq();
    
    return read_size;
}

// 获取环形队列中的数据量
uint32_t mavlink_queue_get_size(void)
{
    return g_mavlink_queue.data_size;
}

// 写入数据到环形队列（在中断中调用）
void mavlink_queue_write(uint8_t *data, uint32_t len)
{
    if (len == 0 || data == NULL)
    {
        return;
    }
    
    uint32_t write_pos = g_mavlink_queue.write_pos;
    uint32_t data_size = g_mavlink_queue.data_size;
    
    // 检查是否有足够空间
    if (data_size + len > RING_BUFFER_SIZE)
    {
        // 队列满，丢弃最旧的数据
        uint32_t overflow = (data_size + len) - RING_BUFFER_SIZE;
        g_mavlink_queue.read_pos = (g_mavlink_queue.read_pos + overflow) % RING_BUFFER_SIZE;
        data_size = RING_BUFFER_SIZE - len;
    }
    
    // 检查是否需要分两次写入（跨边界）
    uint32_t available_to_end = RING_BUFFER_SIZE - write_pos;
    
    if (len <= available_to_end)
    {
        // 一次写入完成
        memcpy(&g_mavlink_queue.buffer[write_pos], data, len);
        g_mavlink_queue.write_pos = (write_pos + len) % RING_BUFFER_SIZE;
    }
    else
    {
        // 需要分两次写入
        memcpy(&g_mavlink_queue.buffer[write_pos], data, available_to_end);
        memcpy(&g_mavlink_queue.buffer[0], &data[available_to_end], len - available_to_end);
        g_mavlink_queue.write_pos = len - available_to_end;
    }
    
    // 原子操作更新数据大小
    g_mavlink_queue.data_size = data_size + len;
}

// 获取文件数量
uint32_t get_file_count(void)
{
    FRESULT res;
    DIR dir;
    FILINFO fno;
    uint32_t count = 0;
    
    res = f_opendir(&dir, SDPath);
    if (res == FR_OK)
    {
        while (1)
        {
            res = f_readdir(&dir, &fno);
            if (res != FR_OK || fno.fname[0] == 0)
            {
                break;
            }
            
            if (!(fno.fattrib & AM_DIR))
            {
                count++;
            }
        }
        f_closedir(&dir);
    }
    
    return count;
}

// 创建新文件
bool create_new_file(data_logger_t *logger)
{
    FRESULT res;
    char filename[32];
    
    // 关闭旧文件
    if (logger->file_open)
    {
        f_sync(&logger->current_file);
        f_close(&logger->current_file);
        logger->file_open = false;
    }
    
    // 获取文件数量作为文件名
    logger->file_count = get_file_count();
    snprintf(filename, sizeof(filename), "%lu.dat", logger->file_count);
    
    // 创建新文件
    res = f_open(&logger->current_file, filename, FA_CREATE_ALWAYS | FA_WRITE);
    if (res != FR_OK)
    {
        return false;
    }
    
    logger->file_open = true;
    logger->file_create_time = HAL_GetTick();
    
    return true;
}

// 初始化数据记录器
void data_logger_init(data_logger_t *logger)
{
    memset(logger, 0, sizeof(data_logger_t));
    
    // 初始化环形队列
    memset(&g_mavlink_queue, 0, sizeof(ring_buffer_t));
    
    // 挂载SD卡
    f_mount(&SDFatFS, SDPath, 1);
    
    // 创建第一个文件
    create_new_file(logger);
    
    
    // 初始化雷达采集时间
    logger->last_radar_time = HAL_GetTick();
}

// 采集并保存雷达数据
static void collect_and_save_radar_data(data_logger_t *logger)
{
    if (!logger->file_open)
    {
        return;
    }
    
    uint16_t radar_buffer[RADAR_SAMPLE_COUNT];
    uint32_t timestamp;
    
    // 使用雷达采集器采集数据
    if (radar_collector_collect(radar_buffer, &timestamp))
    {
        // 写入TLV数据包
        uint32_t data_len = RADAR_SAMPLE_COUNT * 2;  // 10000个uint16_t = 20000字节
        
        // 写入文件（TLV格式）
        bool write_ok = write_tlv_packet(&logger->current_file, TLV_TYPE_RADAR, timestamp, 
                                         (uint8_t*)radar_buffer, data_len);
        
        // 强制同步，确保数据写入SD卡
        f_sync(&logger->current_file);
        
        // 更新雷达采集时间
        logger->last_radar_time = timestamp;
    }
}

// 处理数据记录器（主循环中调用）
void data_logger_process(data_logger_t *logger)
{
    uint32_t current_time = HAL_GetTick();
    static uint8_t write_buffer[65536];  // 使用65536字节块大小以获得最佳性能
    
    // 检查是否需要创建新文件（每分钟）
    if (logger->file_open && 
        (current_time - logger->file_create_time) >= FILE_SAVE_INTERVAL_MS)
    {
        create_new_file(logger);
    }
    
    if (!logger->file_open)
    {
        return;
    }
    
    // 检查飞控数据是否达到落盘阈值
    uint32_t mavlink_size = mavlink_queue_get_size();
    if (mavlink_size >= MAVLINK_FLUSH_THRESHOLD)
    {
        // 读取TLV格式的数据（已经在中断中打包好了）
        // 尽量读取65536字节以获得最佳写入性能
        uint32_t read_size = mavlink_queue_read(write_buffer, sizeof(write_buffer));
        if (read_size > 0)
        {
            // 直接写入文件（已经是TLV格式）
            UINT bw;
            f_write(&logger->current_file, write_buffer, read_size, &bw);
            f_sync(&logger->current_file);  // 同步到SD卡
            logger->mavlink_data_size = 0;
        }
    }
    else
    {
        logger->mavlink_data_size = mavlink_size;
    }
    
    // 检查是否需要采集雷达数据（距离上次采集超过20ms）
    if (radar_collector_should_collect(logger->last_radar_time))
    {
        collect_and_save_radar_data(logger);
        // 同步雷达数据
        f_sync(&logger->current_file);
    }
}

