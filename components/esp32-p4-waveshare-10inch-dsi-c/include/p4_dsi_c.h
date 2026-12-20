// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    P4C_WIDTH = 1280,
    P4C_HEIGHT = 800,
    P4C_STRIDE = P4C_WIDTH * 3,
    P4C_FRAME_BYTES = P4C_STRIDE * P4C_HEIGHT,
    P4C_MAX_CONTACTS = 10,
};

typedef struct p4c_device *p4c_handle_t;

typedef enum {
    P4C_PHY_NANO_LDO3 = 1,  // Claim LDO3 exclusively at 2500 mV.
    P4C_PHY_ALREADY_ON,     // Caller guarantees PHY supply throughout lifetime.
} p4c_phy_t;

typedef struct {
    i2c_master_bus_handle_t i2c; // Borrowed synchronous IDF master, external pull-ups.
    p4c_phy_t phy;              // Required. No implicit rail enable.
} p4c_config_t;

typedef struct {
    uint16_t x, y;
    uint8_t id;
} p4c_point_t;

typedef struct {
    bool fresh; // false means no report. A fresh count of zero means release.
    uint8_t count;
    p4c_point_t points[P4C_MAX_CONTACTS];
} p4c_touch_t;

// Convenience for a verified Nano with the four-pin lead. Caller owns this bus.
esp_err_t p4c_nano_new_bus(i2c_master_bus_handle_t *out);

// One owner task pinned to one CPU, from open through close. No hidden tasks.
// Initialize *out to NULL. If cleanup fails, only close is permitted on *out.
// Requires exclusive use of DSI0. Starts continuous scan at full brightness.
esp_err_t p4c_open(const p4c_config_t *config, p4c_handle_t *out);
esp_err_t p4c_set_brightness(p4c_handle_t dev, unsigned percent); // 0..100
esp_err_t p4c_enable_touch(p4c_handle_t dev); // Optional. Checks GT9271 at 0x14.
esp_err_t p4c_read_touch(p4c_handle_t dev, p4c_touch_t *out);

// Packed B,G,R bytes, RGB888 link. Only write to back. Both addresses are
// driver-owned. Present swaps roles. Pass the complete modified row range.
esp_err_t p4c_buffers(p4c_handle_t dev, uint8_t **back, uint8_t **front);
esp_err_t p4c_present(p4c_handle_t dev, uint8_t *back, unsigned y_begin, unsigned y_end_exclusive);
// Counts DMA completions, not electrical VSYNC edges.
uint32_t p4c_frame_count(p4c_handle_t dev);
esp_err_t p4c_close(p4c_handle_t *dev); // Detach GUI first. Never deletes caller's bus.

#ifdef __cplusplus
}
#endif
