/* Minimal Cortex-M3 firmware used as parser test input. */

#include <stdint.h>

/* .bss */
volatile uint32_t g_tick_count;
uint8_t g_rx_buffer[256];

/* .data */
uint32_t g_baud_rate = 115200u;
int16_t g_calibration[8] = {12, -4, 7, 0, 33, -18, 5, 2};

/* .rodata */
const uint16_t g_crc_table[16] = {
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
    0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF
};

uint16_t compute_crc(const uint8_t *buf, uint32_t len)
{
    uint16_t crc = 0xFFFFu;
    uint32_t i;

    for (i = 0; i < len; i++) {
        crc = (uint16_t)((crc << 4) ^ g_crc_table[((crc >> 12) ^ buf[i]) & 0x0Fu]);
    }
    return crc;
}

void systick_handler(void)
{
    g_tick_count++;
}

void reset_handler(void)
{
    for (;;) {
        g_rx_buffer[g_tick_count & 0xFFu] =
            (uint8_t)compute_crc(g_rx_buffer, (uint32_t)g_baud_rate & 0xFFu);
        g_calibration[0]++;
    }
}
