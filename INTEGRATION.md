# Integration guide

[Quick start](README.md) · [Raw example](examples/raw) · [LVGL example](examples/lvgl)

## Compatibility

* Waveshare ESP32-P4-NANO, silicon v1.0, 16 MiB flash, 32 MiB PSRAM. Only the 1280 × 800 **10.1inch DSI LCD (C)** with GT9271 was tested.
* ESP-IDF 5.5.5 and 6.1.1 only, with the early silicon option and default FreeRTOS. Both SDKs produced correctly framed bars and five independent LVGL touch hits on the same board. The standard-layout release images were build-tested separately.
* The driver uses two lanes at 1250 Mbit/s each and requests an 80 MHz pixel clock. It probes the adapter at 0x45 and touch at 0x14. Use `./tests/run` to check the command sequence and coordinate mapping without a board.

## Nano wiring and power

Check the board revision, cable orientation, contacts and rail ownership **before powering up**. Disconnect power before changing wiring. Use one host and one verified supply path. The Nano example assumes the LCD DSI socket, two lanes, the separate four-pin 5 V / GND / SDA / SCL lead routed to a suitable supply and common ground, SDA GPIO7, SCL GPIO8, 3.3 V-compatible external pull-ups and an exclusive LDO3 connection to VDD_MIPI_DPHY. Never drive an externally powered rail. Check the [Nano schematic](https://files.waveshare.com/wiki/ESP32-P4-NANO/ESP32-P4-NANO-schematic.pdf) against your PCB. Do not infer a cable pinout from the display name.

## Use in your own ESP-IDF project

### Install

Copy [components/p4_dsi_c](components/p4_dsi_c) to your project's `components/p4_dsi_c`. For LVGL also copy [components/p4_dsi_c_lvgl](components/p4_dsi_c_lvgl) to `components/p4_dsi_c_lvgl`. Keep both directory names. The LVGL component manifest pins LVGL automatically.

Alternatively, clone the tagged release from your application root. This keeps both components together and works before publication in the ESP Component Registry.

```sh
git clone --depth 1 --branch v0.1.0 https://github.com/rsispal/esp32-p4-waveshare-10inch-dsi-c.git vendor/p4-display
```

Add one of these lines to your top-level `CMakeLists.txt` before including `project.cmake`. Use the first for raw rendering or the second for LVGL.

```cmake
list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/vendor/p4-display/components/p4_dsi_c")
# list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/vendor/p4-display/components")
```

For either installation method add `p4_dsi_c` or `p4_dsi_c_lvgl` to the consuming component's `PRIV_REQUIRES`. Use `REQUIRES` if its public headers expose these types. Keep Component Manager enabled for LVGL. Select esp32p4 and review the [raw](examples/raw/sdkconfig.defaults) or [LVGL](examples/lvgl/sdkconfig.defaults) settings. Existing sdkconfig values override defaults. Check the flash size and PSRAM speed against your board.

### Start the panel

Use an existing synchronous new-driver I²C master when available. Otherwise call `p4c_nano_new_bus(&bus)` once on the verified Nano. The caller always owns the bus. A typical startup with an existing bus looks like this.

```c
#include "p4_dsi_c.h"

esp_err_t start_display(i2c_master_bus_handle_t bus, p4c_handle_t *out)
{
    const p4c_config_t cfg = {.i2c = bus, .phy = P4C_PHY_NANO_LDO3};
    return p4c_open(&cfg, out);
}
```

Initialize the handle to NULL. Use one task pinned to one CPU for all panel calls, including teardown. The handle exclusively owns DSI0 and its DMA callbacks. Choose P4C_PHY_ALREADY_ON only if the host provides the verified PHY rail for the entire lifetime. No GPIO reset is driven.

* **Backlight** uses `p4c_set_brightness(dev, percent)` with 0–100. Startup requests full brightness. Zero can make an otherwise working image invisible.
* **Touch** is optional. Call `p4c_enable_touch` then `p4c_read_touch`. Check the error first. A report with fresh false means no new data. A fresh zero count means release. Poll at roughly 8–16 ms. The driver checks product ID and acknowledges reports without changing Goodix configuration. It accepts up to ten contact records. The LVGL pointer uses the first contact.
* **Raw rendering** uses `p4c_buffers` and `p4c_present`. Draw only in the current back buffer. Memory holds blue, green, red bytes in order, 3840 bytes per line. The wire format is RGB888. The two full driver-owned buffers require 6,144,000 bytes plus alignment and overhead. On success the buffers switch roles. Fetch them again for the next frame. Redraw the full image or synchronize unchanged areas yourself. The dirty interval covers every row modified since that buffer was last displayed, with an exclusive end. Use 0 and P4C_HEIGHT for a full redraw.
* **LVGL** is opt-in. Use [24-bit colour](examples/lvgl/sdkconfig.defaults) and stride alignment 1. See the [working setup](examples/lvgl/main/main.c). After lv_init and tick setup, attach once with `p4c_lvgl_attach(dev, true, &port)` using a NULL-initialized port. Pass false for display only. Run lv_timer_handler on the owner task and check p4c_lvgl_status after each iteration. Use p4c_lvgl_set_filter to observe contacts or consume a wake gesture. Keep all normal rendering in LVGL. For temporary direct painters, suspend LVGL on the same task, restore the original front buffer order and invalidate the entire active screen before resuming.
* **Shutdown** stops UI updates, detaches the LVGL port, then calls `p4c_close(&dev)`. Remove the I²C bus only after closing all clients. A failed open normally unwinds resources. If the handle remains non-NULL, retry close before releasing shared resources. Closing does not guarantee the adapter powers off.

## Why this sequence

Native DPI scanout stays active. There is no transition through the host pattern generator. This avoided an intermittent one-column alignment defect in the original tests. It does not establish a silicon defect. The component retains the six separate checked adapter writes, a 1000 ms hold, a repeated brightness pair, and the exact DCS parameters and delays. We observed better visibility with that extra pair. The bridge part and register semantics remain unidentified.

Each tested IDF release selects the next DMA buffer **before** the frame callback. A colour-transfer callback alone is too early to resume drawing. The port waits for the frame counter to advance after the draw submission. It includes both the previous and current dirty rows because LVGL DIRECT copies the previous changes into the spare buffer. On a failed handoff or 100 ms timeout, stop rendering and close. Recheck DMA ordering before supporting another SDK.

I²C transfers and frame handoff have timeouts. IDF can wait internally for the PHY or DBI FIFO during startup. If your application has a hard deadline, supervise startup separately.

## Troubleshooting

| Symptom | First check |
|---|---|
| Probe or transfer fails at 0x45 | Check header wiring and supply with power removed before changing connections. Check for a second I²C owner. |
| Backlight only | Check the LCD socket, ribbon contact side at both ends, PHY supply, DCS errors and PSRAM allocation. An ACK alone cannot establish video. |
| Touch unavailable | Check for the GT9271 at 0x14. The raw chart can run without touch. The LVGL example requests touch explicitly. |
| Missing right edge | Try the raw example from a cold start and avoid switching the DSI host pattern generator. |
| DMA underrun under load | Compare with the raw example. Check PSRAM bandwidth and internal RAM headroom before enabling execution from PSRAM. |

## Driver references

* Waveshare [timing macro](https://github.com/waveshareteam/Waveshare-ESP32-components/blob/75dde91aa2384add30068f991ea6de21bdda36b5/display/lcd/esp_lcd_dsi/include/esp_lcd_dsi.h#L346-L364) and [control path](https://github.com/waveshareteam/Waveshare-ESP32-components/blob/75dde91aa2384add30068f991ea6de21bdda36b5/display/lcd/esp_lcd_dsi/esp_lcd_dsi.c#L48-L143)
* Raspberry Pi [brightness callback](https://github.com/raspberrypi/linux/blob/fefecb86ee4660ce19924b2d36c61c8e5a9e883e/drivers/gpu/drm/panel/panel-waveshare-dsi.c#L424-L449) and [touch orientation](https://github.com/raspberrypi/linux/blob/5aeecea9f4a45248bcf564dec924965e066a7bfd/arch/arm/boot/dts/overlays/vc4-kms-dsi-waveshare-panel-overlay.dts#L105-L131)
* ESP-IDF [v5.5.5 DMA callback](https://github.com/espressif/esp-idf/blob/b774170ff46c393eeb5e495ea37936038d3f4f4f/components/esp_lcd/dsi/esp_lcd_panel_dpi.c#L71-L99) and [v6.1.1 DMA callback](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_lcd/dsi/esp_lcd_panel_dpi.c#L84-L111)
