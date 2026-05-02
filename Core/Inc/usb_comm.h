#ifndef USB_COMM_H
#define USB_COMM_H

#include <stdint.h>
#include "radar_collector.h"

// Packet magic
#define USB_MAGIC0  0xFEU
#define USB_MAGIC1  0xEDU

// Command codes (host→device and device→host share the same namespace)
#define USB_CMD_REPORT      0x01U   // device→host: measurement report
#define USB_CMD_GET_CFG     0x10U   // host→device: request config
#define USB_CMD_SET_CFG     0x11U   // host→device: write config fields
#define USB_CMD_SAVE_CFG    0x12U   // host→device: persist config to flash
#define USB_CMD_CFG_DATA    0x13U   // device→host: config data response
#define USB_CMD_GET_ADC     0x20U   // host→device: request ADC buffer
#define USB_CMD_ADC_DATA    0x21U   // device→host: ADC data (32KB raw u16)
#define USB_CMD_GET_AMPL    0x22U   // host→device: request FFT amplitudes
#define USB_CMD_AMPL_DATA   0x23U   // device→host: ampl data (2×8192 f32)
#define USB_CMD_ACK         0x80U   // device→host: command accepted
#define USB_CMD_NACK        0x81U   // device→host: command rejected

// Shared buffers exposed by radar_parse.c
extern uint16_t adcbuf2[RADAR_SAMPLE_COUNT];
extern float    radar_ampl_saved[2][RADAR_SAMPLE_COUNT / 2];

void usb_comm_init(void);
void usb_comm_process(void);
void usb_comm_report(float dist_m, uint8_t quality, int32_t laserdist_mm, uint8_t pll_locked);
void usb_comm_rx(const uint8_t *data, uint32_t len);

extern volatile uint8_t g_reconfig_pending;

#endif // USB_COMM_H
