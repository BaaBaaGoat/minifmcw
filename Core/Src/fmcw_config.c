#include "fmcw_config.h"
#include "stm32h7xx_hal.h"
#include "radar_collector.h"
#include "string.h"

#define PLL_FSTART          5500000000ULL   // sweep start frequency (Hz)
#define PLL_FSTOP           5750000000ULL   // sweep stop frequency (Hz)

_Static_assert(sizeof(fmcw_config_t) <= 64, "fmcw_config_t too large for 64-byte flash buffer");

fmcw_config_t g_config;

void config_defaults(void)
{
    g_config.magic        = CONFIG_MAGIC;
    g_config.version      = CONFIG_VERSION;
    g_config.usart2_baud  = 921600;
    g_config.usart2_swap  = 0;
    g_config._pad1        = 0;
    g_config.protocol     = PROTO_MAVLINK_PX4;
    g_config._pad0        = 0;
    g_config.pll_fstart   = PLL_FSTART;
    g_config.pll_fstop    = PLL_FSTOP;
    g_config.highpass_coe = 5.0f;
    g_config.filtcoe      = 12.0f;
    g_config.filtcoe2     = 0.1f;
    g_config.distcal      = -0.25f;
    g_config.crc          = 0;
}

static uint32_t crc32_compute(const uint8_t *buf, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFU;
    for (uint32_t i = 0; i < len; i++) {
        crc ^= buf[i];
        for (int b = 0; b < 8; b++)
            crc = (crc >> 1) ^ (0xEDB88320U & (uint32_t)(-(int32_t)(crc & 1U)));
    }
    return ~crc;
}

static uint32_t config_crc(const fmcw_config_t *c)
{
    return crc32_compute((const uint8_t *)c, offsetof(fmcw_config_t, crc));
}

void config_load(void)
{
    const fmcw_config_t *flash = (const fmcw_config_t *)CONFIG_FLASH_ADDR;
    if (flash->magic   == CONFIG_MAGIC   &&
        flash->version == CONFIG_VERSION &&
        flash->crc     == config_crc(flash))
    {
        g_config = *flash;
    } else {
        config_defaults();
    }
}

void config_save(void)
{
    g_config.crc = config_crc(&g_config);

    // STM32H7 flash programs in 32-byte (256-bit) flashwords.
    // Buffer must be 32-byte aligned and padded to a multiple of 32 bytes.
    __attribute__((aligned(32))) uint8_t buf[64];
    memset(buf, 0xFF, sizeof(buf));
    memcpy(buf, &g_config, sizeof(g_config));

    HAL_FLASH_Unlock();

    FLASH_EraseInitTypeDef erase = {
        .TypeErase    = FLASH_TYPEERASE_SECTORS,
        .Banks        = FLASH_BANK_2,
        .Sector       = FLASH_SECTOR_3,
        .NbSectors    = 1,
        .VoltageRange = FLASH_VOLTAGE_RANGE_3,
    };
    uint32_t sector_error;
    HAL_FLASHEx_Erase(&erase, &sector_error);

    for (uint32_t i = 0; i < sizeof(buf) / 32U; i++) {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_FLASHWORD,
                          CONFIG_FLASH_ADDR + i * 32U,
                          (uint32_t)(buf + i * 32U));
    }

    HAL_FLASH_Lock();
}
