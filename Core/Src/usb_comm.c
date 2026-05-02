#include "usb_comm.h"
#include "fmcw_config.h"
#include "usbd_cdc_if.h"
#include "main.h"
#include "string.h"

// ---------------------------------------------------------------------------
// Packet format:
//   [0xFE][0xED][CMD][LEN_LO][LEN_HI][HDR_CRC8][PAYLOAD...]
//   HDR_CRC8 = CRC8(poly 0x31) over {CMD, LEN_LO, LEN_HI}
// ---------------------------------------------------------------------------

#define HDR_SIZE  6U
#define TX_CHUNK  2048U

// ---------------------------------------------------------------------------
// CRC8 (poly 0x31, Dallas/Maxim)
// ---------------------------------------------------------------------------
static uint8_t crc8(const uint8_t *buf, uint32_t len)
{
    uint8_t crc = 0;
    while (len--) {
        crc ^= *buf++;
        for (int i = 0; i < 8; i++)
            crc = (crc & 0x80U) ? ((uint8_t)((crc << 1) ^ 0x31U)) : (uint8_t)(crc << 1);
    }
    return crc;
}

// ---------------------------------------------------------------------------
// TX engine: one or two segments (header + data)
// All CDC_Transmit_FS calls come from usb_comm_process() (main-loop context).
// send_small / send_large only SET UP the state; no CDC call from ISR.
// ---------------------------------------------------------------------------
static struct {
    const uint8_t *ptr;
    uint32_t       len;
} tx_seg[2];
static uint8_t  tx_seg_count;
static uint8_t  tx_seg_idx;
static uint32_t tx_seg_offset;

static uint8_t  hdr_buf[HDR_SIZE];
static uint8_t  small_buf[64];   // header+payload for small responses

// Pending large TX (set from ISR, consumed by main loop)
static struct {
    uint8_t        pending;
    uint8_t        cmd;
    const uint8_t *data;
    uint32_t       data_len;
} pend;

// ---------------------------------------------------------------------------
static void tx_build_header(uint8_t cmd, uint16_t payload_len)
{
    hdr_buf[0] = USB_MAGIC0;
    hdr_buf[1] = USB_MAGIC1;
    hdr_buf[2] = cmd;
    hdr_buf[3] = (uint8_t)(payload_len & 0xFF);
    hdr_buf[4] = (uint8_t)(payload_len >> 8);
    hdr_buf[5] = crc8(&hdr_buf[2], 3);
}

static void tx_start_large(uint8_t cmd, const uint8_t *data, uint32_t data_len)
{
    tx_build_header(cmd, (uint16_t)(data_len & 0xFFFFU));
    tx_seg[0].ptr = hdr_buf; tx_seg[0].len = HDR_SIZE;
    tx_seg[1].ptr = data;    tx_seg[1].len = data_len;
    tx_seg_count  = 2;
    tx_seg_idx    = 0;
    tx_seg_offset = 0;
}

// ---------------------------------------------------------------------------
// send_small: builds header+payload into small_buf, marks 1-segment TX.
// Safe to call from main-loop; also safe from ISR (no CDC call made here).
// ---------------------------------------------------------------------------
static void send_small(uint8_t cmd, const uint8_t *payload, uint16_t len)
{
    if (tx_seg_count || pend.pending) return;   // TX busy

    small_buf[0] = USB_MAGIC0;
    small_buf[1] = USB_MAGIC1;
    small_buf[2] = cmd;
    small_buf[3] = (uint8_t)(len & 0xFF);
    small_buf[4] = (uint8_t)(len >> 8);
    small_buf[5] = crc8(&small_buf[2], 3);
    if (len && payload) memcpy(&small_buf[6], payload, len);

    tx_seg[0].ptr = small_buf; tx_seg[0].len = HDR_SIZE + len;
    tx_seg_count  = 1;
    tx_seg_idx    = 0;
    tx_seg_offset = 0;
}

// ---------------------------------------------------------------------------
// send_large: stores a pending large TX; main loop picks it up.
// Safe to call from ISR.
// ---------------------------------------------------------------------------
static void send_large(uint8_t cmd, const uint8_t *data, uint32_t data_len)
{
    pend.cmd      = cmd;
    pend.data     = data;
    pend.data_len = data_len;
    pend.pending  = 1;   // main loop will start TX when free
}

// ---------------------------------------------------------------------------
// usb_comm_process: call from main loop every iteration.
// ---------------------------------------------------------------------------
void usb_comm_process(void)
{
    // If TX is free and a large transfer is pending, start it.
    if (tx_seg_count == 0 && pend.pending) {
        pend.pending = 0;
        tx_start_large(pend.cmd, pend.data, pend.data_len);
    }

    if (tx_seg_count == 0) return;

    const uint8_t *base  = tx_seg[tx_seg_idx].ptr + tx_seg_offset;
    uint32_t       left  = tx_seg[tx_seg_idx].len  - tx_seg_offset;
    uint32_t       chunk = (left < TX_CHUNK) ? left : TX_CHUNK;

    if (CDC_Transmit_FS((uint8_t *)base, (uint16_t)chunk) != USBD_OK)
        return;  // USB busy, retry next call

    tx_seg_offset += chunk;
    if (tx_seg_offset >= tx_seg[tx_seg_idx].len) {
        tx_seg_idx++;
        tx_seg_offset = 0;
        if (tx_seg_idx >= tx_seg_count) {
            tx_seg_count = 0;   // transfer done
            dbg_printf("USB TX done\r\n");
        }
    }
}

// ---------------------------------------------------------------------------
// Config payload (host <-> device, 40 bytes)
// ---------------------------------------------------------------------------
typedef struct {
    uint32_t usart2_baud;
    uint8_t  usart2_swap;   // 0=Normal, 1=TX/RX swapped
    uint8_t  _pad1;
    uint8_t  protocol;
    uint8_t  _pad;
    uint64_t pll_fstart;
    uint64_t pll_fstop;
    float    highpass_coe;
    float    filtcoe;
    float    filtcoe2;
    float    distcal;
} usb_cfg_payload_t;

_Static_assert(sizeof(usb_cfg_payload_t) + HDR_SIZE <= sizeof(small_buf),
               "usb_cfg_payload_t + header exceeds small_buf");

// ---------------------------------------------------------------------------
// Measurement report (call from main loop when result is ready)
// ---------------------------------------------------------------------------
void usb_comm_report(float dist_m, uint8_t quality, int32_t laserdist_mm, uint8_t pll_locked)
{
    uint8_t payload[10];
    memcpy(&payload[0], &dist_m,       4);
    payload[4] = quality;
    memcpy(&payload[5], &laserdist_mm, 4);
    payload[9] = pll_locked;
    send_small(USB_CMD_REPORT, payload, sizeof(payload));
}

// ---------------------------------------------------------------------------
// Command handler (called from RX parser, in USB ISR context)
// ---------------------------------------------------------------------------
static void handle_command(uint8_t cmd, const uint8_t *payload, uint16_t len)
{
    dbg_printf("USB CMD 0x%02X len=%u tx=%u pend=%u\r\n",
               cmd, len, tx_seg_count, pend.pending);
    switch (cmd) {

    case USB_CMD_GET_CFG: {
        usb_cfg_payload_t p = {0};
        p.usart2_baud  = g_config.usart2_baud;
        p.usart2_swap  = g_config.usart2_swap;
        p._pad1        = 0;
        p.protocol     = g_config.protocol;
        p.pll_fstart   = g_config.pll_fstart;
        p.pll_fstop    = g_config.pll_fstop;
        p.highpass_coe = g_config.highpass_coe;
        p.filtcoe      = g_config.filtcoe;
        p.filtcoe2     = g_config.filtcoe2;
        p.distcal      = g_config.distcal;
        send_small(USB_CMD_CFG_DATA, (uint8_t *)&p, sizeof(p));
        break;
    }

    case USB_CMD_SET_CFG:
        if (len >= sizeof(usb_cfg_payload_t)) {
            const usb_cfg_payload_t *p = (const usb_cfg_payload_t *)payload;
            g_config.usart2_baud  = p->usart2_baud;
            g_config.usart2_swap  = p->usart2_swap;
            g_config.protocol     = p->protocol;
            g_config.pll_fstart   = p->pll_fstart;
            g_config.pll_fstop    = p->pll_fstop;
            g_config.highpass_coe = p->highpass_coe;
            g_config.filtcoe      = p->filtcoe;
            g_config.filtcoe2     = p->filtcoe2;
            g_config.distcal      = p->distcal;
            send_small(USB_CMD_ACK, NULL, 0);
        } else {
            send_small(USB_CMD_NACK, NULL, 0);
        }
        break;

    case USB_CMD_SAVE_CFG:
        config_save();
        g_reconfig_pending = 1;
        send_small(USB_CMD_ACK, NULL, 0);
        break;

    case USB_CMD_GET_ADC:
        send_large(USB_CMD_ADC_DATA,
                   (const uint8_t *)adcbuf2,
                   RADAR_SAMPLE_COUNT * sizeof(uint16_t));
        break;

    case USB_CMD_GET_AMPL:
        // payload[0] = direction (0 or 1); default 0
        {
            uint8_t dir = (len >= 1 && payload[0] < 2) ? payload[0] : 0;
            send_large(USB_CMD_AMPL_DATA,
                       (const uint8_t *)radar_ampl_saved[dir],
                       (RADAR_SAMPLE_COUNT / 4) * sizeof(float));
        }
        break;

    default:
        send_small(USB_CMD_NACK, NULL, 0);
        break;
    }
}

// ---------------------------------------------------------------------------
// RX parser (byte-by-byte, called from USB ISR via CDC_Receive_FS)
// ---------------------------------------------------------------------------
static struct {
    enum { S_MAGIC0, S_MAGIC1, S_CMD, S_LEN_LO, S_LEN_HI, S_HDR_CRC, S_PAYLOAD } state;
    uint8_t  cmd;
    uint16_t payload_len;
    uint16_t payload_idx;
    uint8_t  payload_buf[64];
} rx;

void usb_comm_rx(const uint8_t *data, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++) {
        uint8_t b = data[i];
        switch (rx.state) {
        case S_MAGIC0: if (b == USB_MAGIC0) rx.state = S_MAGIC1; break;
        case S_MAGIC1: rx.state = (b == USB_MAGIC1) ? S_CMD : S_MAGIC0; break;
        case S_CMD:    rx.cmd   = b; rx.state = S_LEN_LO; break;
        case S_LEN_LO: rx.payload_len = b; rx.state = S_LEN_HI; break;
        case S_LEN_HI: rx.payload_len |= (uint16_t)(b << 8); rx.state = S_HDR_CRC; break;
        case S_HDR_CRC: {
            uint8_t hdr[3] = { rx.cmd,
                                (uint8_t)(rx.payload_len & 0xFF),
                                (uint8_t)(rx.payload_len >> 8) };
            if (b != crc8(hdr, 3)) { rx.state = S_MAGIC0; break; }
            rx.payload_idx = 0;
            if (rx.payload_len == 0) {
                handle_command(rx.cmd, NULL, 0);
                rx.state = S_MAGIC0;
            } else {
                rx.state = S_PAYLOAD;
            }
            break;
        }
        case S_PAYLOAD:
            if (rx.payload_idx < sizeof(rx.payload_buf))
                rx.payload_buf[rx.payload_idx] = b;
            rx.payload_idx++;
            if (rx.payload_idx >= rx.payload_len) {
                handle_command(rx.cmd, rx.payload_buf, rx.payload_len);
                rx.state = S_MAGIC0;
            }
            break;
        }
    }
}

volatile uint8_t g_reconfig_pending = 0;

void usb_comm_init(void)
{
    memset(&rx,   0, sizeof(rx));
    memset(&pend, 0, sizeof(pend));
    rx.state     = S_MAGIC0;
    tx_seg_count = 0;
}
