// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lvgl.h"
#include "p4_dsi_c.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct p4c_lvgl *p4c_lvgl_t;

// Initialize *out to NULL. Attach only once to a panel.
// Call after lv_init() on the panel owner task. Supply a working LVGL tick.
// The port owns one display and optional pointer, not the panel or tick source.
esp_err_t p4c_lvgl_attach(p4c_handle_t dev, bool touch, p4c_lvgl_t *out);
lv_display_t *p4c_lvgl_display(p4c_lvgl_t port);
esp_err_t p4c_lvgl_status(p4c_lvgl_t port); // Check after every lv_timer_handler().
// Optional owner-task hook. Return true to consume a touch (e.g. wake).
// A zero-contact report is also delivered for a read error or stale press.
typedef bool (*p4c_lvgl_filter_t)(void *ctx, const p4c_touch_t *sample, esp_err_t error);
void p4c_lvgl_set_filter(p4c_lvgl_t port, p4c_lvgl_filter_t filter, void *ctx);
void p4c_lvgl_detach(p4c_lvgl_t *port);

#ifdef __cplusplus
}
#endif
