// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stddef.h>
#include "p4_dsi_c.h"

typedef esp_err_t (*p4c_write_fn)(void *ctx, uint8_t cmd, const uint8_t *data,
                                  size_t size, unsigned hold_ms);
esp_err_t p4c_configure(p4c_write_fn write, void *ctx);
esp_err_t p4c_brightness_pair(p4c_write_fn write, void *ctx, unsigned percent);
esp_err_t p4c_dcs(p4c_write_fn write, void *ctx);
esp_err_t p4c_decode(const uint8_t *data, unsigned count, p4c_touch_t *out);
