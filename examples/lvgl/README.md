# Waveshare 10.1inch DSI LCD (C) · LVGL touch targets

Experimental on early ESP32-P4. Use **ESP-IDF 5.5.5 or 6.1.1**, PSRAM and the pre-v3 silicon option. Check the [Nano wiring and PHY supply](https://github.com/rsispal/esp32-p4-waveshare-10inch-dsi-c/blob/v0.2.0/INTEGRATION.md#nano-wiring-and-power) before applying power.

Run `idf.py build` here. On a dedicated test board, run `idf.py -p PORT flash monitor` with your serial port. Flashing overwrites the application and partition table.

Tap each corner target and the centre. Only the touched button should turn green. Check for a continuous white border.
