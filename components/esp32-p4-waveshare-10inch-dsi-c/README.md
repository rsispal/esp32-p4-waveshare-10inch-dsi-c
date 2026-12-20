# esp32-p4-waveshare-10inch-dsi-c

[Waveshare SKU 23450 · Product page](https://www.waveshare.com/product/10.1inch-dsi-lcd-c.htm) · [Installation wiki](https://www.waveshare.com/wiki/10.1inch_DSI_LCD_%28C%29)

Drive the 1280 × 800 Waveshare 10.1inch DSI LCD (C) with native ESP-IDF DSI, two RGB888 buffers, adjustable backlight and optional GT9271 touch. No LVGL dependency.

```sh
idf.py add-dependency "rsispal/esp32-p4-waveshare-10inch-dsi-c==0.2.0"
```

Experimental on early ESP32-P4. Use **ESP-IDF 5.5.5 or 6.1.1**, PSRAM and the pre-v3 silicon option. Check the [Nano wiring and PHY supply](https://github.com/rsispal/esp32-p4-waveshare-10inch-dsi-c/blob/v0.2.0/INTEGRATION.md#nano-wiring-and-power) before applying power.

Include `p4_dsi_c.h`. Open the panel from one pinned task, draw into the back buffer and call `p4c_present`.

[Example and settings](https://github.com/rsispal/esp32-p4-waveshare-10inch-dsi-c/tree/v0.2.0/examples/raw) · [Integration guide](https://github.com/rsispal/esp32-p4-waveshare-10inch-dsi-c/blob/v0.2.0/INTEGRATION.md)

Copyright 2026 Rav Sispal. Apache-2.0. Provided as is, without warranty.
