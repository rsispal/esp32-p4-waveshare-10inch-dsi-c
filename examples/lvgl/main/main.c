// SPDX-License-Identifier: Apache-2.0
#include "p4_dsi_c_lvgl.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static uint32_t millis(void)
{
    return esp_timer_get_time() / 1000;
}

static void tap(lv_event_t *event)
{
    lv_obj_t *button = lv_event_get_target(event);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x117750), 0);
    lv_label_set_text(lv_obj_get_child(button, 0), "Matched");
}

static void build_screen(lv_obj_t *screen)
{
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111418), 0);
    lv_obj_set_style_border_color(screen, lv_color_white(), 0);
    lv_obj_set_style_border_width(screen, 1, 0);
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "1280 x 800     /     Tap each target to turn it green");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -90);
    const lv_align_t align[] = {LV_ALIGN_TOP_LEFT, LV_ALIGN_TOP_RIGHT,
                                LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_RIGHT, LV_ALIGN_CENTER};
    const char *names[] = {"Top left", "Top right", "Bottom left", "Bottom right", "Centre"};
    for (int i = 0; i < 5; ++i) {
        lv_obj_t *b = lv_button_create(screen);
        lv_obj_set_size(b, 166, 92);
        lv_obj_align(b, align[i], i == 4 ? 0 : (i & 1 ? -18 : 18), i == 4 ? 0 : (i < 2 ? 18 : -18));
        lv_obj_add_event_cb(b, tap, LV_EVENT_CLICKED, NULL);
        lv_obj_t *label = lv_label_create(b);
        lv_label_set_text(label, names[i]);
        lv_obj_center(label);
    }
}

void app_main(void)
{
    i2c_master_bus_handle_t bus = NULL;
    p4c_handle_t dev = NULL;
    p4c_lvgl_t port = NULL;
    lv_init();
    lv_tick_set_cb(millis);
    esp_err_t err = p4c_nano_new_bus(&bus);
    if (err == ESP_OK) {
        const p4c_config_t cfg = {.i2c = bus, .phy = P4C_PHY_NANO_LDO3};
        err = p4c_open(&cfg, &dev);
    }
    if (err == ESP_OK) err = p4c_lvgl_attach(dev, true, &port);
    if (err == ESP_OK) {
        build_screen(lv_display_get_screen_active(p4c_lvgl_display(port)));
        do {
            lv_timer_handler();
            err = p4c_lvgl_status(port);
            vTaskDelay(pdMS_TO_TICKS(2) + 1);
        } while (err == ESP_OK);
    }
    ESP_LOGE("example", "Stopped: %s", esp_err_to_name(err));
    p4c_lvgl_detach(&port);
    if (dev && p4c_close(&dev) != ESP_OK) return;
    if (bus) ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_del_master_bus(bus));
}
