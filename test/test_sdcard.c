#include "test.h"
#include "fatfs.h"
#include "usbd_cdc_if.h"
#include "stm32h7xx_hal.h"
#include "bsp_driver_sd.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

extern SD_HandleTypeDef hsd1;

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
    UINT bw;
    uint32_t start_time, end_time;
    const uint32_t test_size = 16 * 1024 * 1024; // 16MB
    static uint8_t write_buffer[65536]; // 支持最大块大小65536字节
    uint32_t bytes_written = 0;
    uint32_t i;
    
    // 挂载SD卡文件系统
    res = f_mount(&SDFatFS, SDPath, 1);
    if (res != FR_OK)
    {
        usb_printf("SD卡挂载失败: %d\r\n", res);
        return;
    }
    usb_printf("SD卡挂载成功\r\n");
    
    // ========== 显示SD卡速度等级信息 ==========
    usb_printf("\r\n========== SD卡速度等级信息 ==========\r\n");
    HAL_SD_CardStatusTypeDef card_status;
    if (HAL_SD_GetCardStatus(&hsd1, &card_status) == HAL_OK)
    {
        usb_printf("速度等级 (Speed Class): %u\r\n", card_status.SpeedClass);
        usb_printf("UHS速度等级 (UHS Speed Grade): %u\r\n", card_status.UhsSpeedGrade);
        usb_printf("视频速度等级 (Video Speed Class): %u\r\n", card_status.VideoSpeedClass);
        usb_printf("性能移动 (Performance Move): %u\r\n", card_status.PerformanceMove);
        uint32_t bus_width = 1;
        if (card_status.DataBusWidth == 1)
            bus_width = 4;
        else if (card_status.DataBusWidth == 2)
            bus_width = 8;
        usb_printf("数据总线宽度: %lu 位\r\n", bus_width);
    }
    else
    {
        usb_printf("获取SD卡状态失败\r\n");
    }
    
    // ========== 测试0: 底层SD卡写入速度测试（会破坏文件系统）==========
    usb_printf("\r\n========== 测试0: 底层SD卡写入速度测试 ==========\r\n");
    usb_printf("警告: 此测试会直接写入SD卡，会破坏文件系统！\r\n");
    usb_printf("测试完成后需要重新格式化SD卡（mkfs）\r\n\r\n");
    
    // 获取SD卡信息
    HAL_SD_CardInfoTypeDef card_info;
    if (HAL_SD_GetCardInfo(&hsd1, &card_info) == HAL_OK)
    {
        const char* card_type_str;
        if (card_info.CardType == CARD_SDSC)
            card_type_str = "SDSC (标准容量)";
        else if (card_info.CardType == CARD_SDHC_SDXC)
            card_type_str = "SDHC/SDXC (高容量)";
        else
            card_type_str = "未知";
        
        usb_printf("卡类型: %s\r\n", card_type_str);
        usb_printf("物理块数: %lu\r\n", card_info.BlockNbr);
        usb_printf("物理块大小: %lu 字节\r\n", card_info.BlockSize);
        usb_printf("物理容量: %lu MB\r\n", card_info.BlockNbr * card_info.BlockSize / (1024 * 1024));
        usb_printf("逻辑块数: %lu\r\n", card_info.LogBlockNbr);
        usb_printf("逻辑块大小: %lu 字节\r\n", card_info.LogBlockSize);
        usb_printf("逻辑容量: %lu MB\r\n", card_info.LogBlockNbr * card_info.LogBlockSize / (1024 * 1024));
        usb_printf("总扇区数: %lu\r\n\r\n", card_info.LogBlockNbr);
    }
    
    // 定义要测试的块大小（以扇区为单位，每个扇区512字节）
    const uint32_t sector_block_sizes[] = {2, 4, 8, 16, 32, 64, 128}; // 对应1KB, 2KB, 4KB, 8KB, 16KB, 32KB, 64KB
    const int num_sector_blocks = sizeof(sector_block_sizes) / sizeof(sector_block_sizes[0]);
    const uint32_t test_sectors = test_size / 512; // 16MB = 32768扇区
    
    // 测试每个块大小
    for (int block_idx = 0; block_idx < num_sector_blocks; block_idx++)
    {
        uint32_t sectors_per_block = sector_block_sizes[block_idx];
        uint32_t block_size_bytes = sectors_per_block * 512;
        
        usb_printf("---------- 块大小: %u 扇区 (%u 字节) ----------\r\n", sectors_per_block, block_size_bytes);
        
        // 从扇区0开始写入（会覆盖文件系统）
        uint32_t start_sector = 0;
        uint32_t sectors_written = 0;
        
        // 记录开始时间
        start_time = HAL_GetTick();
        
        // 写入测试数据
        while (sectors_written < test_sectors)
        {
            uint32_t sectors_to_write = test_sectors - sectors_written;
            if (sectors_to_write > sectors_per_block)
            {
                sectors_to_write = sectors_per_block;
            }
            
            // 更新缓冲区内容
            for (i = 0; i < sectors_to_write * 512; i++)
            {
                write_buffer[i] = (uint8_t)((sectors_written * 512 + i) & 0xFF);
            }
            
            // 等待SD卡就绪
            uint32_t wait_timeout = HAL_GetTick();
            while (BSP_SD_GetCardState() != SD_TRANSFER_OK)
            {
                if ((HAL_GetTick() - wait_timeout) > 1000) // 1秒超时
                {
                    usb_printf("SD卡未就绪\r\n");
                    break;
                }
                HAL_Delay(1);
            }
            
            // 直接写入SD卡（使用轮询模式，更简单可靠）
            if (BSP_SD_WriteBlocks((uint32_t*)write_buffer, start_sector + sectors_written, sectors_to_write, 5000) != MSD_OK)
            {
                usb_printf("写入失败: 扇区 %lu\r\n", start_sector + sectors_written);
                break;
            }
            
            // 等待写入完成（轮询模式会自动等待）
            while (BSP_SD_GetCardState() != SD_TRANSFER_OK)
            {
                HAL_Delay(1);
            }
            
            sectors_written += sectors_to_write;
        }
        
        // 记录结束时间
        end_time = HAL_GetTick();
        uint32_t elapsed_ms = end_time - start_time;
        float elapsed_sec = elapsed_ms / 1000.0f;
        float speed_mbps = (test_size / (1024.0f * 1024.0f)) / elapsed_sec;
        
        usb_printf("写入完成: %lu 扇区 (%lu bytes)\r\n", sectors_written, sectors_written * 512);
        usb_printf("耗时: %lu ms (%.2f 秒)\r\n", elapsed_ms, elapsed_sec);
        usb_printf("写入速度: %.2f MB/s\r\n", speed_mbps);
        usb_printf("写入次数: %lu 次\r\n\r\n", sectors_written / sectors_per_block);
    }
    
    usb_printf("底层写入测试完成！文件系统已被破坏，需要重新格式化。\r\n");
    usb_printf("==========================================\r\n\r\n");
    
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
    
    // ========== 测试2: 测试不同写入块大小的性能 ==========
    usb_printf("\r\n========== 测试2: 测试不同写入块大小的性能 ==========\r\n");
    usb_printf("测试写入16M数据，使用不同的块大小\r\n\r\n");
    
    // 定义要测试的块大小
    const uint32_t block_sizes[] = {1024, 2048, 4096, 8192, 16384, 32768, 65536};
    const int num_block_sizes = sizeof(block_sizes) / sizeof(block_sizes[0]);
    
    // 初始化写入缓冲区（使用模式数据以便验证）
    for (i = 0; i < sizeof(write_buffer); i++)
    {
        write_buffer[i] = (uint8_t)(i & 0xFF);
    }
    
    // 测试每个块大小
    for (int block_idx = 0; block_idx < num_block_sizes; block_idx++)
    {
        uint32_t block_size = block_sizes[block_idx];
        char filename[32];
        snprintf(filename, sizeof(filename), "%u.dat", block_size);
        
        usb_printf("---------- 块大小: %u 字节 ----------\r\n", block_size);
        
        // 删除旧文件（如果存在）
        f_unlink(filename);
        
        // 创建新文件
        res = f_open(&file, filename, FA_CREATE_ALWAYS | FA_WRITE);
        if (res != FR_OK)
        {
            usb_printf("创建文件失败: %d\r\n", res);
            continue;
        }
        
        // 记录开始时间
        start_time = HAL_GetTick();
        
        // 写入16M数据
        bytes_written = 0;
        while (bytes_written < test_size)
        {
            uint32_t to_write = test_size - bytes_written;
            if (to_write > block_size)
            {
                to_write = block_size;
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
                break;
            }
            
            bytes_written += bw;
        }
        
        // 同步文件
        f_sync(&file);
        f_close(&file);
        
        // 记录结束时间
        end_time = HAL_GetTick();
        uint32_t elapsed_ms = end_time - start_time;
        float elapsed_sec = elapsed_ms / 1000.0f;
        float speed_mbps = (test_size / (1024.0f * 1024.0f)) / elapsed_sec;
        
        usb_printf("写入完成: %lu bytes (16 MB)\r\n", bytes_written);
        usb_printf("耗时: %lu ms (%.2f 秒)\r\n", elapsed_ms, elapsed_sec);
        usb_printf("写入速度: %.2f MB/s\r\n", speed_mbps);
        usb_printf("写入次数: %lu 次\r\n\r\n", bytes_written / block_size);
    }
    
    usb_printf("所有块大小测试完成!\r\n");
    
    usb_printf("\r\n测试完成!\r\n");
}