#include "test.h"
#include "fatfs.h"
#include "usbd_cdc_if.h"
#include "stm32h7xx_hal.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

// 辅助函数：通过USB串口发送字符串
static void usb_printf(const char *format, ...)
{
    char buffer[256];
    va_list args;
    va_start(args, format);
    int len = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    
    if (len > 0 && len < sizeof(buffer))
    {
        // 等待USB CDC就绪
        while (CDC_Transmit_FS((uint8_t*)buffer, len) != USBD_OK)
        {
            HAL_Delay(1);
        }
        HAL_Delay(10); // 给USB传输一些时间
    }
}

void test_sdcard()
{
    FRESULT res;
    DIR dir;
    FILINFO fno;
    FIL file;
    UINT bw, br;
    uint32_t start_time, end_time;
    const char *test_filename = "test_16m.dat";
    const uint32_t test_size = 16 * 1024 * 1024; // 16MB
    uint8_t write_buffer[4096];
    uint8_t read_buffer[4096];
    uint32_t bytes_written = 0;
    uint32_t bytes_read = 0;
    uint32_t i;
    uint8_t data_match = 1;
    
    // 挂载SD卡文件系统
    res = f_mount(&SDFatFS, SDPath, 1);
    if (res != FR_OK)
    {
        usb_printf("SD卡挂载失败: %d\r\n", res);
        return;
    }
    usb_printf("SD卡挂载成功\r\n");
    
    // ========== 测试1: 列出SD卡中所有文件 ==========
    usb_printf("\r\n========== 测试1: 列出SD卡中所有文件 ==========\r\n");
    
    res = f_opendir(&dir, SDPath);
    if (res == FR_OK)
    {
        usb_printf("文件列表:\r\n");
        while (1)
        {
            res = f_readdir(&dir, &fno);
            if (res != FR_OK || fno.fname[0] == 0)
            {
                break; // 读取完毕或出错
            }
            
            if (fno.fattrib & AM_DIR)
            {
                usb_printf("[DIR]  %s\r\n", fno.fname);
            }
            else
            {
                usb_printf("[FILE] %s  (%lu bytes)\r\n", fno.fname, fno.fsize);
            }
        }
        f_closedir(&dir);
    }
    else
    {
        usb_printf("打开目录失败: %d\r\n", res);
    }
    
    // ========== 测试2: 创建文件并写入16M数据 ==========
    usb_printf("\r\n========== 测试2: 创建文件并写入16M数据 ==========\r\n");
    
    // 删除旧文件（如果存在）
    f_unlink(test_filename);
    
    // 创建新文件
    res = f_open(&file, test_filename, FA_CREATE_ALWAYS | FA_WRITE);
    if (res != FR_OK)
    {
        usb_printf("创建文件失败: %d\r\n", res);
        return;
    }
    
    // 初始化写入缓冲区（使用模式数据以便验证）
    for (i = 0; i < sizeof(write_buffer); i++)
    {
        write_buffer[i] = (uint8_t)(i & 0xFF);
    }
    
    // 记录开始时间
    start_time = HAL_GetTick();
    usb_printf("开始写入数据...\r\n");
    
    // 写入16M数据
    bytes_written = 0;
    while (bytes_written < test_size)
    {
        uint32_t to_write = test_size - bytes_written;
        if (to_write > sizeof(write_buffer))
        {
            to_write = sizeof(write_buffer);
        }
        
        // 更新缓冲区内容（使用位置相关的模式）
        for (i = 0; i < to_write; i++)
        {
            write_buffer[i] = (uint8_t)((bytes_written + i) & 0xFF);
        }
        
        res = f_write(&file, write_buffer, to_write, &bw);
        if (res != FR_OK || bw != to_write)
        {
            usb_printf("写入失败: res=%d, bw=%u, expected=%lu\r\n", res, bw, to_write);
            f_close(&file);
            return;
        }
        
        bytes_written += bw;
        
//        // 每写入1MB显示一次进度
//        if ((bytes_written % (1024 * 1024)) == 0)
//        {
//            usb_printf("已写入: %lu MB / 16 MB\r\n", bytes_written / (1024 * 1024));
//        }
    }
    
    // 同步文件
    f_sync(&file);
    f_close(&file);
    
    // 记录结束时间
    end_time = HAL_GetTick();
    uint32_t elapsed_ms = end_time - start_time;
    float elapsed_sec = elapsed_ms / 1000.0f;
    float speed_mbps = (test_size / (1024.0f * 1024.0f)) / elapsed_sec;
    
    usb_printf("写入完成!\r\n");
    usb_printf("写入大小: %lu bytes (16 MB)\r\n", bytes_written);
    usb_printf("耗时: %lu ms (%.2f 秒)\r\n", elapsed_ms, elapsed_sec);
    usb_printf("写入速度: %.2f MB/s\r\n", speed_mbps);
    
    // ========== 测试3: 读取文件并验证数据一致性 ==========
    usb_printf("\r\n========== 测试3: 读取文件并验证数据一致性 ==========\r\n");
    
    // 打开文件读取
    res = f_open(&file, test_filename, FA_READ);
    if (res != FR_OK)
    {
        usb_printf("打开文件失败: %d\r\n", res);
        return;
    }
    
    // 记录开始时间
    start_time = HAL_GetTick();
    usb_printf("开始读取数据...\r\n");
    
    // 读取并验证数据
    bytes_read = 0;
    data_match = 1;
    
    while (bytes_read < test_size)
    {
        uint32_t to_read = test_size - bytes_read;
        if (to_read > sizeof(read_buffer))
        {
            to_read = sizeof(read_buffer);
        }
        
        res = f_read(&file, read_buffer, to_read, &br);
        if (res != FR_OK || br != to_read)
        {
            usb_printf("读取失败: res=%d, br=%u, expected=%lu\r\n", res, br, to_read);
            f_close(&file);
            return;
        }
        
        // 验证数据
        for (i = 0; i < br; i++)
        {
            uint8_t expected = (uint8_t)((bytes_read + i) & 0xFF);
            if (read_buffer[i] != expected)
            {
                usb_printf("数据不匹配! 位置: %lu, 期望: 0x%02X, 实际: 0x%02X\r\n", 
                          bytes_read + i, expected, read_buffer[i]);
                data_match = 0;
                break;
            }
        }
        
        if (!data_match)
        {
            break;
        }
        
        bytes_read += br;
        
        // 每读取1MB显示一次进度
        if ((bytes_read % (1024 * 1024)) == 0)
        {
            usb_printf("已读取: %lu MB / 16 MB\r\n", bytes_read / (1024 * 1024));
        }
    }
    
    f_close(&file);
    
    // 记录结束时间
    end_time = HAL_GetTick();
    elapsed_ms = end_time - start_time;
    elapsed_sec = elapsed_ms / 1000.0f;
    speed_mbps = (test_size / (1024.0f * 1024.0f)) / elapsed_sec;
    
    usb_printf("读取完成!\r\n");
    usb_printf("读取大小: %lu bytes (16 MB)\r\n", bytes_read);
    usb_printf("耗时: %lu ms (%.2f 秒)\r\n", elapsed_ms, elapsed_sec);
    usb_printf("读取速度: %.2f MB/s\r\n", speed_mbps);
    
    // 验证结果
    if (data_match && bytes_read == test_size)
    {
        usb_printf("\r\n========== 测试结果: 通过! ==========\r\n");
        usb_printf("所有数据验证一致!\r\n");
    }
    else
    {
        usb_printf("\r\n========== 测试结果: 失败! ==========\r\n");
        if (!data_match)
        {
            usb_printf("数据验证失败!\r\n");
        }
        if (bytes_read != test_size)
        {
            usb_printf("读取大小不匹配! 期望: %lu, 实际: %lu\r\n", test_size, bytes_read);
        }
    }
    
    usb_printf("\r\n测试完成!\r\n");
}