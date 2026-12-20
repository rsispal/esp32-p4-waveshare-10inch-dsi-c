// SPDX-License-Identifier: Apache-2.0
#include "protocol.h"

// Observed commands, not a register specification. See README for provenance.
esp_err_t p4c_brightness_pair(p4c_write_fn write, void *ctx, unsigned percent)
{
    if (percent > 100) return ESP_ERR_INVALID_ARG;
    const uint8_t level = 255 - (percent * 255 + 50) / 100;
    const uint8_t apply = 1;
    esp_err_t err = write(ctx, 0xab, &level, 1, 0);
    if (err != ESP_OK) return err;
    return write(ctx, 0xaa, &apply, 1, 0);
}

esp_err_t p4c_configure(p4c_write_fn write, void *ctx)
{
    static const uint8_t init[][2] = {
        {0xc0, 1}, {0xc2, 1}, {0xac, 1}, {0xab, 0}, {0xaa, 1}, {0xad, 1},
    };
    for (unsigned i = 0; i < sizeof(init) / sizeof(init[0]); ++i) {
        esp_err_t err = write(ctx, init[i][0], &init[i][1], 1, init[i][0] == 0xad ? 1000 : 0);
        if (err != ESP_OK) return err;
    }
    return p4c_brightness_pair(write, ctx, 100);
}

esp_err_t p4c_dcs(p4c_write_fn write, void *ctx)
{
    const uint8_t zero = 0;
    esp_err_t err = write(ctx, 0x01, NULL, 0, 120);
    if (err == ESP_OK) err = write(ctx, 0x36, &zero, 1, 0);
    if (err == ESP_OK) err = write(ctx, 0x11, &zero, 1, 120);
    if (err == ESP_OK) err = write(ctx, 0x29, &zero, 1, 20);
    return err;
}

esp_err_t p4c_decode(const uint8_t *data, unsigned count, p4c_touch_t *out)
{
    *out = (p4c_touch_t){0};
    if (count > P4C_MAX_CONTACTS) return ESP_ERR_INVALID_SIZE;
    for (unsigned i = 0; i < count; ++i, data += 8) {
        unsigned u = data[1] | ((unsigned)data[2] << 8);
        unsigned v = data[3] | ((unsigned)data[4] << 8);
        if (u >= P4C_HEIGHT || v >= P4C_WIDTH) return ESP_ERR_INVALID_RESPONSE;
        out->points[i] = (p4c_point_t){ .id = data[0] & 15, .x = v, .y = P4C_HEIGHT - 1 - u };
    }
    out->fresh = true;
    out->count = count;
    return ESP_OK;
}
