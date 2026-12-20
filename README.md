# Waveshare 10.1inch DSI LCD (C) for ESP32-P4

[Waveshare SKU 23450 · Product page](https://www.waveshare.com/product/10.1inch-dsi-lcd-c.htm) · [Installation wiki](https://www.waveshare.com/wiki/10.1inch_DSI_LCD_%28C%29)

An ESP-IDF driver for the **1280 × 800 C model** with RGB888 graphics, backlight control and GT9271 touch. LVGL 9.2.2 is optional.

[Waveshare’s Nano BSP 3.1.0](https://components.espressif.com/components/waveshare/esp32_p4_nano/versions/3.1.0/readme?language=en) officially supports this display **only on ESP32-P4 rev 3.x**. I built this driver to use the panel on my rev 1.0 Nano without the BSP. **Pre-v3 support is experimental.** [Tested on one board](INTEGRATION.md#compatibility).

## Try it on a Waveshare ESP32-P4-NANO

1. **Power off first.** Connect the ribbon to **LCD** and the separate lead to **5 V, GND, SDA → GPIO7, SCL → GPIO8**. Check [ribbon orientation, pull-ups and LDO3](INTEGRATION.md#nano-wiring-and-power) before applying power.
2. Activate **ESP-IDF 5.5.5 or 6.1.1**. From the repository root, run

   ```sh
   cd examples/raw
   idf.py build
   ```

3. **Flashing replaces the application and partition table.** On a test board, run `idf.py -p PORT flash monitor`, replacing `PORT` with your serial port.
4. Check for a thin white border on all four sides. Tap to switch between vertical and horizontal bars. For a five-point touch test, repeat with [examples/lvgl](examples/lvgl).

## Use it in your project

From your ESP-IDF project root, choose **one** command. The LVGL adapter installs the driver and LVGL automatically.

```sh
# Raw framebuffer and touch
idf.py add-dependency "rsispal/esp32-p4-waveshare-10inch-dsi-c==0.2.0"

# Or LVGL and touch
idf.py add-dependency "rsispal/esp32-p4-waveshare-10inch-dsi-c-lvgl==0.2.0"
```

Match the early silicon and PSRAM settings in the [raw](examples/raw/sdkconfig.defaults) or [LVGL](examples/lvgl/sdkconfig.defaults) defaults. Run all display calls from one pinned task. See the [raw example](examples/raw/main/main.c) or [integration guide](INTEGRATION.md) for initialization and local installation.

## Credit and disclaimer

If you use this library, please credit **[Rav Sispal](https://github.com/rsispal)** in your documentation or About screen. Keep applicable [attribution notices](NOTICE) when redistributing under [Apache-2.0](LICENSE).

Use at your own risk. The software is provided **as is**, without warranty or guarantee of compatibility. To the extent permitted by law, the author and contributors accept no liability for loss or damage arising from its use, including hardware damage or data loss.
