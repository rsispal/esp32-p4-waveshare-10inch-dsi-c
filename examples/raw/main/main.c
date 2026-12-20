// SPDX-License-Identifier: Apache-2.0
#include "p4_dsi_c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static void chart(uint8_t *dst, bool horizontal)
{
    static const uint32_t colors[] = {
        0x242424, 0x0000ff, 0xff0000, 0xff00ff, 0x00ff00, 0x00ffff, 0xffff00, 0xeeeeee,
    };
    for (int y = 0; y < P4C_HEIGHT; ++y) {
        for (int x = 0; x < P4C_WIDTH; ++x) {
            uint32_t c = colors[horizontal ? y / (P4C_HEIGHT / 8) : x / (P4C_WIDTH / 8)];
            if (x == 0 || y == 0 || x == P4C_WIDTH-1 || y == P4C_HEIGHT-1) c = 0xffffff;
            else if (x == 1 || y == 1 || x == P4C_WIDTH-2 || y == P4C_HEIGHT-2) c = 0;
            *dst++ = c;
            *dst++ = c >> 8;
            *dst++ = c >> 16;
        }
    }
}

static esp_err_t run_chart(p4c_handle_t dev)
{
    bool horizontal = false, down = false;
    esp_err_t err = p4c_enable_touch(dev);
    bool touch = err == ESP_OK;
    if (!touch) ESP_LOGW("raw", "Touch unavailable (%s), keeping chart", esp_err_to_name(err));
    for (;;) {
        uint8_t *back, *front;
        err = p4c_buffers(dev, &back, &front);
        if (err != ESP_OK) return err;
        chart(back, horizontal);
        err = p4c_present(dev, back, 0, P4C_HEIGHT);
        if (err != ESP_OK) return err;
        ESP_LOGI("raw", "%s bars submitted", horizontal ? "Horizontal" : "Vertical");
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(10) + 1);
            if (!touch) continue;
            p4c_touch_t report;
            err = p4c_read_touch(dev, &report);
            if (err != ESP_OK) return err;
            if (!report.fresh) continue;
            bool tap = !down && report.count;
            down = report.count != 0;
            if (tap) break;
        }
        horizontal = !horizontal;
    }
}

void app_main(void)
{
    i2c_master_bus_handle_t bus = NULL;
    p4c_handle_t dev = NULL;
    esp_err_t err = p4c_nano_new_bus(&bus);
    if (err == ESP_OK) {
        const p4c_config_t cfg = {.i2c = bus, .phy = P4C_PHY_NANO_LDO3};
        err = p4c_open(&cfg, &dev);
    }
    if (err == ESP_OK) err = run_chart(dev);
    ESP_LOGE("raw", "Stopped: %s", esp_err_to_name(err));
    if (dev && p4c_close(&dev) != ESP_OK) return;
    if (bus) ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_del_master_bus(bus));
}
