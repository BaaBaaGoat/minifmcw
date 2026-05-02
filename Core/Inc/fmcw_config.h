#ifndef FMCW_CONFIG_H
#define FMCW_CONFIG_H

#include <stdint.h>

#define CONFIG_MAGIC    0x464D4357U  // "FMCW"
#define CONFIG_VERSION  1U
#define CONFIG_FLASH_ADDR  0x08160000U  // Bank 2 Sector 3

typedef enum {
    PROTO_MAVLINK_PX4 = 0,
    PROTO_MAVLINK_APM = 1,
    PROTO_MSP         = 2,
    PROTO_TLV         = 3,
} fmcw_protocol_t;

typedef struct {
    uint32_t magic;
    uint32_t version;

    // USART2 (flight controller link)
    uint32_t usart2_baud;
    uint8_t  usart2_swap;       // 0=Normal, 1=TX/RX pins swapped
    uint8_t  _pad1;
    uint8_t  protocol;          // fmcw_protocol_t
    uint8_t  _pad0;

    // Radar sweep parameters
    uint64_t pll_fstart;        // Hz
    uint64_t pll_fstop;         // Hz

    // Radar algorithm parameters
    float    highpass_coe;
    float    filtcoe;
    float    filtcoe2;
    float    distcal;

    uint32_t crc;               // CRC32 of all bytes before this field
} fmcw_config_t;

extern fmcw_config_t g_config;

void config_defaults(void);
void config_load(void);
void config_save(void);

#endif // FMCW_CONFIG_H
