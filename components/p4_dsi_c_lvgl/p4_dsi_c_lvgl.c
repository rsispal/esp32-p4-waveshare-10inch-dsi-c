// SPDX-License-Identifier: Apache-2.0
#include "p4_dsi_c_lvgl.h"
#include "esp_log.h"
#include <stdlib.h>

_Static_assert(LV_COLOR_DEPTH == 24 && LV_DRAW_BUF_STRIDE_ALIGN == 1,
               "Use packed RGB888 and LVGL stride alignment 1");

struct p4c_lvgl {
    p4c_handle_t dev;
    lv_display_t *display;
    lv_indev_t *pointer;
    esp_err_t status;
    int top, end, prev_top, prev_end;
    lv_point_t point;
    bool pressed;
    uint32_t last_sample, last_error;
    bool backoff, contact;
    p4c_lvgl_filter_t filter;
    void *context;
};

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    p4c_lvgl_t p = lv_display_get_driver_data(display);
    if (area->y1 < p->top) p->top = area->y1;
    if (area->y2 + 1 > p->end) p->end = area->y2 + 1;
    if (lv_display_flush_is_last(display)) {
        // DIRECT mode also copies previous dirty regions to this back buffer.
        int y0 = p->top < p->prev_top ? p->top : p->prev_top;
        int y1 = p->end > p->prev_end ? p->end : p->prev_end;
        p->status = p4c_present(p->dev, pixels, y0, y1);
        if (p->status != ESP_OK) {
            // No further rendering after an uncertain handoff.
            lv_timer_pause(lv_display_get_refr_timer(display));
            ESP_LOGE("p4c_lvgl", "Scanout stopped: %s", esp_err_to_name(p->status));
        }
        p->prev_top = p->top;
        p->prev_end = p->end;
        p->top = P4C_HEIGHT;
        p->end = 0;
    }
    lv_display_flush_ready(display);
}

void p4c_lvgl_set_filter(p4c_lvgl_t p, p4c_lvgl_filter_t filter, void *ctx)
{
    if (!p) return;
    p->filter = filter;
    p->context = ctx;
}

static void release_pointer(p4c_lvgl_t p, esp_err_t error)
{
    const p4c_touch_t release = {.fresh = true};
    if (p->filter) p->filter(p->context, &release, error);
    p->contact = p->pressed = false;
}

static void read_pointer(lv_indev_t *input, lv_indev_data_t *data)
{
    p4c_lvgl_t p = lv_indev_get_driver_data(input);
    if (!p->backoff || lv_tick_elaps(p->last_error) >= 250) {
        p4c_touch_t sample;
        esp_err_t err = p4c_read_touch(p->dev, &sample);
        if (err != ESP_OK) {
            if (!p->backoff) ESP_LOGW("p4c_lvgl", "Touch: %s", esp_err_to_name(err));
            p->last_error = lv_tick_get();
            p->backoff = true;
            release_pointer(p, err);
        } else {
            p->backoff = false;
            if (sample.fresh) {
                p->last_sample = lv_tick_get();
                bool consumed = p->filter && p->filter(p->context, &sample, ESP_OK);
                p->contact = sample.count != 0;
                p->pressed = p->contact && !consumed;
                if (p->pressed) {
                    p->point.x = sample.points[0].x;
                    p->point.y = sample.points[0].y;
                }
            }
        }
    }
    if (p->contact && lv_tick_elaps(p->last_sample) > 160) release_pointer(p, ESP_OK);
    data->point = p->point;
    data->state = p->pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

esp_err_t p4c_lvgl_attach(p4c_handle_t dev, bool touch, p4c_lvgl_t *out)
{
    if (!out) return ESP_ERR_INVALID_ARG;
    if (*out) return ESP_ERR_INVALID_STATE;
    uint8_t *back, *front;
    esp_err_t err = p4c_buffers(dev, &back, &front);
    if (err == ESP_OK && touch) err = p4c_enable_touch(dev);
    if (err != ESP_OK) return err;
    p4c_lvgl_t p = calloc(1, sizeof(*p));
    if (!p) return ESP_ERR_NO_MEM;
    p->dev = dev;
    p->top = p->prev_top = P4C_HEIGHT;
    p->display = lv_display_create(P4C_WIDTH, P4C_HEIGHT);
    if (!p->display) {
        free(p);
        return ESP_ERR_NO_MEM;
    }
    lv_display_set_driver_data(p->display, p);
    lv_display_set_color_format(p->display, LV_COLOR_FORMAT_RGB888);
    lv_display_set_buffers(p->display, back, front, P4C_FRAME_BYTES, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(p->display, flush);
    lv_timer_set_period(lv_display_get_refr_timer(p->display), 16);
    if (touch) {
        p->pointer = lv_indev_create();
        if (!p->pointer) {
            p4c_lvgl_detach(&p);
            return ESP_ERR_NO_MEM;
        }
        lv_indev_set_type(p->pointer, LV_INDEV_TYPE_POINTER);
        lv_indev_set_display(p->pointer, p->display);
        lv_indev_set_driver_data(p->pointer, p);
        lv_indev_set_read_cb(p->pointer, read_pointer);
        lv_timer_set_period(lv_indev_get_read_timer(p->pointer), 8);
    }
    *out = p;
    return ESP_OK;
}

lv_display_t *p4c_lvgl_display(p4c_lvgl_t p)
{
    return p ? p->display : NULL;
}

esp_err_t p4c_lvgl_status(p4c_lvgl_t p)
{
    return p ? p->status : ESP_ERR_INVALID_ARG;
}

void p4c_lvgl_detach(p4c_lvgl_t *port)
{
    if (!port || !*port) return;
    p4c_lvgl_t p = *port;
    if (p->pointer) lv_indev_delete(p->pointer);
    lv_display_delete(p->display);
    free(p);
    *port = NULL;
}
