# esp32-p4-waveshare-10inch-dsi-c-lvgl

[Waveshare SKU 23450 · Product page](https://www.waveshare.com/product/10.1inch-dsi-lcd-c.htm) · [Installation wiki](https://www.waveshare.com/wiki/10.1inch_DSI_LCD_%28C%29)

Use LVGL 9.2.2 direct rendering and GT9271 pointer input on the Waveshare 10.1inch DSI LCD (C). The registry dependency pulls in the matching `esp32-p4-waveshare-10inch-dsi-c` and LVGL. For manual installation, copy both display components.

```sh
idf.py add-dependency "rsispal/esp32-p4-waveshare-10inch-dsi-c-lvgl==0.2.0"
```

Experimental on early ESP32-P4. Use **ESP-IDF 5.5.5 or 6.1.1**, PSRAM and the pre-v3 silicon option. Check the [Nano wiring and PHY supply](https://github.com/rsispal/esp32-p4-waveshare-10inch-dsi-c/blob/v0.2.0/INTEGRATION.md#nano-wiring-and-power) before applying power.

Enable 24-bit colour and stride alignment 1. Include `p4_dsi_c_lvgl.h`. Initialize LVGL and its tick, open the panel and call `p4c_lvgl_attach`. Keep the display and LVGL on the same pinned task.

[Example and settings](https://github.com/rsispal/esp32-p4-waveshare-10inch-dsi-c/tree/v0.2.0/examples/lvgl) · [Integration guide](https://github.com/rsispal/esp32-p4-waveshare-10inch-dsi-c/blob/v0.2.0/INTEGRATION.md)

Copyright 2026 Rav Sispal. Apache-2.0. Provided as is, without warranty.
