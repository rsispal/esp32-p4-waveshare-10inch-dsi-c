// SPDX-License-Identifier: Apache-2.0
#include "protocol.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"

#if !CONFIG_IDF_TARGET_ESP32P4 || !CONFIG_ESP32P4_SELECTS_REV_LESS_V3
#error "Select the ESP32-P4 early silicon target for this experimental port."
#endif
#if (ESP_IDF_VERSION != ESP_IDF_VERSION_VAL(5,5,5) && ESP_IDF_VERSION != ESP_IDF_VERSION_VAL(6,1,1)) || CONFIG_FREERTOS_SMP
#error "Frame handoff validated against the IDF 5.5.5 and 6.1.1 default FreeRTOS implementation only."
#endif

static const char *TAG = "p4_dsi_c";
static atomic_flag claimed = ATOMIC_FLAG_INIT; // One physical DSI host.
struct p4c_device {
    TaskHandle_t owner;
    i2c_master_bus_handle_t i2c;
    i2c_master_dev_handle_t adapter, touch;
    esp_ldo_channel_handle_t rail;
    esp_lcd_dsi_bus_handle_t dsi;
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_handle_t panel;
    uint8_t *front, *back;
    atomic_uint frames;
    bool touch_ready, stopped;
};

static bool owner(p4c_handle_t d)
{
    return d && d->owner == xTaskGetCurrentTaskHandle();
}

esp_err_t p4c_nano_new_bus(i2c_master_bus_handle_t *out)
{
    if (!out) return ESP_ERR_INVALID_ARG;
    const i2c_master_bus_config_t bus = {
        .i2c_port = I2C_NUM_1, .sda_io_num = GPIO_NUM_7, .scl_io_num = GPIO_NUM_8,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
    };
    return i2c_new_master_bus(&bus, out);
}

static esp_err_t add_device(p4c_handle_t d, uint8_t addr, i2c_master_dev_handle_t *out)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr,
        .scl_speed_hz = 100000, .flags.disable_ack_check = false,
    };
    return i2c_master_bus_add_device(d->i2c, &cfg, out);
}

static esp_err_t send_i2c(void *ctx, uint8_t cmd, const uint8_t *data, size_t n, unsigned ms)
{
    p4c_handle_t d = ctx;
    if (n != 1) return ESP_ERR_INVALID_SIZE;
    const uint8_t pair[] = {cmd, *data};
    esp_err_t err = i2c_master_transmit(d->adapter, pair, sizeof(pair), 100);
    if (err != ESP_OK) ESP_LOGE(TAG, "0x45 %02x=%02x: %s", cmd, *data, esp_err_to_name(err));
    if (err == ESP_OK && ms) vTaskDelay(pdMS_TO_TICKS(ms) + 1);
    return err;
}

static esp_err_t send_dcs(void *ctx, uint8_t cmd, const uint8_t *data, size_t n, unsigned ms)
{
    p4c_handle_t d = ctx;
    esp_err_t err = esp_lcd_panel_io_tx_param(d->io, cmd, data, n);
    if (err != ESP_OK) ESP_LOGE(TAG, "DCS 0x%02x: %s", cmd, esp_err_to_name(err));
    if (err == ESP_OK && ms) vTaskDelay(pdMS_TO_TICKS(ms) + 1);
    return err;
}

static bool IRAM_ATTR frame_done(esp_lcd_panel_handle_t panel,
                                esp_lcd_dpi_panel_event_data_t *event, void *ctx)
{
    p4c_handle_t d = ctx;
    atomic_fetch_add_explicit(&d->frames, 1, memory_order_relaxed);
    return false;
}

#define CHECK(op) do { \
    esp_err_t rc_ = (op); \
    if (rc_ != ESP_OK) { ESP_LOGE(TAG, "%s: %s", #op, esp_err_to_name(rc_)); return rc_; } \
} while (0)

static esp_err_t start(p4c_handle_t d, p4c_phy_t phy)
{
    if (phy == P4C_PHY_NANO_LDO3) {
        const esp_ldo_channel_config_t supply = {
            .chan_id = 3, .voltage_mv = 2500, .flags.adjustable = true,
        };
        CHECK(esp_ldo_acquire_channel(&supply, &d->rail));
    }
    const esp_lcd_dsi_bus_config_t bus = {
        .bus_id = 0, .num_data_lanes = 2, .lane_bit_rate_mbps = 1250,
        .phy_clk_src = MIPI_DSI_PHY_PLLREF_CLK_SRC_DEFAULT_LEGACY,
        .flags.clock_lane_force_hs = false,
    };
    const esp_lcd_dbi_io_config_t dbi = {
        .virtual_channel = 0, .lcd_cmd_bits = 8, .lcd_param_bits = 8,
    };
    CHECK(esp_lcd_new_dsi_bus(&bus, &d->dsi));
    CHECK(esp_lcd_new_panel_io_dbi(d->dsi, &dbi, &d->io));
    CHECK(add_device(d, 0x45, &d->adapter));
    CHECK(i2c_master_probe(d->i2c, 0x45, 100));
    CHECK(p4c_configure(send_i2c, d));
    const esp_lcd_dpi_panel_config_t video = {
        .virtual_channel = 0, .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_PLL_F240M,
        .dpi_clock_freq_mhz = 80, .num_fbs = 2, .flags.disable_lp = false,
        .in_color_format = LCD_COLOR_FMT_RGB888, .out_color_format = LCD_COLOR_FMT_RGB888,
        .video_timing = {
            .h_size = P4C_WIDTH, .v_size = P4C_HEIGHT,
            .hsync_front_porch = 20, .hsync_pulse_width = 40, .hsync_back_porch = 156,
            .vsync_front_porch = 40, .vsync_pulse_width = 40, .vsync_back_porch = 48,
        },
    };
    CHECK(esp_lcd_new_panel_dpi(d->dsi, &video, &d->panel));
    const esp_lcd_dpi_panel_event_callbacks_t callbacks = {.on_frame_buf_complete = frame_done};
    CHECK(esp_lcd_dpi_panel_register_event_callbacks(d->panel, &callbacks, d));
    CHECK(p4c_dcs(send_dcs, d));
    CHECK(esp_lcd_panel_init(d->panel));
    void *front = NULL, *back = NULL;
    CHECK(esp_lcd_dpi_panel_get_frame_buffer(d->panel, 2, &front, &back));
    if (!front || !back || front == back) return ESP_ERR_INVALID_STATE;
    d->front = front;
    d->back = back;
    return ESP_OK;
}

esp_err_t p4c_open(const p4c_config_t *cfg, p4c_handle_t *out)
{
    if (!out || !cfg || !cfg->i2c ||
        (cfg->phy != P4C_PHY_NANO_LDO3 && cfg->phy != P4C_PHY_ALREADY_ON)) return ESP_ERR_INVALID_ARG;
    if (*out) return ESP_ERR_INVALID_STATE;
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    if (chip.model != CHIP_ESP32P4 || chip.revision > CONFIG_ESP_REV_MAX_FULL) return ESP_ERR_NOT_SUPPORTED;
    if (!esp_psram_is_initialized() || xTaskGetCoreID(NULL) == tskNO_AFFINITY) return ESP_ERR_INVALID_STATE;
    if (atomic_flag_test_and_set(&claimed)) return ESP_ERR_INVALID_STATE;
    p4c_handle_t d = heap_caps_calloc(1, sizeof(*d), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!d) {
        atomic_flag_clear(&claimed);
        return ESP_ERR_NO_MEM;
    }
    atomic_init(&d->frames, 0);
    d->i2c = cfg->i2c;
    d->owner = xTaskGetCurrentTaskHandle();
    esp_err_t err = start(d, cfg->phy);
    if (err != ESP_OK) {
        // Keep a handle for retrying close if a resource cannot be released.
        if (p4c_close(&d) != ESP_OK) *out = d;
        return err;
    }
    *out = d;
    return ESP_OK;
}

uint32_t p4c_frame_count(p4c_handle_t d)
{
    return owner(d) ? atomic_load(&d->frames) : 0;
}

esp_err_t p4c_close(p4c_handle_t *handle)
{
    if (!handle || !*handle) return ESP_ERR_INVALID_ARG;
    p4c_handle_t d = *handle;
    if (!owner(d)) return ESP_ERR_INVALID_STATE;
    d->stopped = true;
    if (d->touch) { CHECK(i2c_master_bus_rm_device(d->touch)); d->touch = NULL; }
    if (d->panel) { CHECK(esp_lcd_panel_del(d->panel)); d->panel = NULL; }
    if (d->adapter) { CHECK(i2c_master_bus_rm_device(d->adapter)); d->adapter = NULL; }
    if (d->io) { CHECK(esp_lcd_panel_io_del(d->io)); d->io = NULL; }
    if (d->dsi) { CHECK(esp_lcd_del_dsi_bus(d->dsi)); d->dsi = NULL; }
    if (d->rail) { CHECK(esp_ldo_release_channel(d->rail)); d->rail = NULL; }
    free(d);
    *handle = NULL;
    atomic_flag_clear(&claimed);
    return ESP_OK;
}

esp_err_t p4c_set_brightness(p4c_handle_t d, unsigned percent)
{
    if (!owner(d) || d->stopped) return ESP_ERR_INVALID_STATE;
    return p4c_brightness_pair(send_i2c, d, percent);
}

esp_err_t p4c_buffers(p4c_handle_t d, uint8_t **back, uint8_t **front)
{
    if (!back || !front || back == front) return ESP_ERR_INVALID_ARG;
    if (!owner(d) || d->stopped) return ESP_ERR_INVALID_STATE;
    *back = d->back;
    *front = d->front;
    return ESP_OK;
}

esp_err_t p4c_present(p4c_handle_t d, uint8_t *back, unsigned first, unsigned end)
{
    if (!owner(d) || d->stopped) return ESP_ERR_INVALID_STATE;
    if (back != d->back || first >= end || end > P4C_HEIGHT) return ESP_ERR_INVALID_ARG;
    esp_err_t err = esp_lcd_panel_draw_bitmap(d->panel, 0, first, P4C_WIDTH, end, back);
    // Both pinned releases select the next DMA list before frame_done. Read the epoch
    // after submission on the IRQ's CPU, even if that costs an extra frame.
    unsigned before = atomic_load(&d->frames);
    int64_t deadline = esp_timer_get_time() + 100000;
    while (err == ESP_OK && atomic_load(&d->frames) == before) {
        if (esp_timer_get_time() >= deadline) err = ESP_ERR_TIMEOUT;
        else vTaskDelay(1);
    }
    if (err != ESP_OK) {
        d->stopped = true; // Ownership uncertain. Do not render into either buffer.
        return err;
    }
    d->back = d->front;
    d->front = back;
    return ESP_OK;
}

static esp_err_t gt_read(p4c_handle_t d, uint16_t reg, uint8_t *out, size_t bytes)
{
    const uint8_t addr[] = {reg >> 8, reg & 255};
    return i2c_master_transmit_receive(d->touch, addr, 2, out, bytes, 40);
}

esp_err_t p4c_enable_touch(p4c_handle_t d)
{
    if (!owner(d) || d->stopped) return ESP_ERR_INVALID_STATE;
    if (d->touch_ready) return ESP_OK;
    CHECK(i2c_master_probe(d->i2c, 0x14, 60));
    if (!d->touch) CHECK(add_device(d, 0x14, &d->touch));
    uint8_t product[4];
    CHECK(gt_read(d, 0x8140, product, sizeof product));
    if (memcmp(product, "9271", 4)) return ESP_ERR_NOT_SUPPORTED;
    d->touch_ready = true;
    return ESP_OK;
}

esp_err_t p4c_read_touch(p4c_handle_t d, p4c_touch_t *out)
{
    if (!out) return ESP_ERR_INVALID_ARG;
    *out = (p4c_touch_t){0};
    if (!owner(d) || d->stopped || !d->touch_ready) return ESP_ERR_INVALID_STATE;
    uint8_t status, data[8 * P4C_MAX_CONTACTS];
    esp_err_t err = gt_read(d, 0x814e, &status, 1);
    if (err != ESP_OK || !(status & 0x80)) return err;
    unsigned n = status & 15;
    if (n && n <= P4C_MAX_CONTACTS) {
        err = gt_read(d, 0x814f, data, 8 * n);
        if (err != ESP_OK) return err;
    }
    const uint8_t ack[] = {0x81, 0x4e, 0};
    err = i2c_master_transmit(d->touch, ack, sizeof ack, 40);
    if (err != ESP_OK) return err;
    return p4c_decode(data, n, out);
}
