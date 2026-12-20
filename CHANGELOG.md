# Changelog

## 0.1.0

First standalone release. Experimental on early ESP32-P4.

- `p4_dsi_c` drives the 1280 × 800 C display using native ESP-IDF DSI, two RGB888 buffers, checked I²C startup, brightness and GT9271 touch.
- `p4_dsi_c_lvgl` adds LVGL 9.2.2 direct rendering, pointer input and an optional touch filter.
- Raw colour bars and a five-target LVGL example exercise the display and touch on ESP-IDF 5.5.5 and 6.1.1.
