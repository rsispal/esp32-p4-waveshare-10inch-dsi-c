idf_component_register(SRCS "src/p4_dsi_c.c" "src/protocol.c"
                       INCLUDE_DIRS "include"
                       PRIV_INCLUDE_DIRS "src"
                       REQUIRES esp_driver_i2c esp_lcd
                       PRIV_REQUIRES esp_hw_support esp_psram esp_timer esp_system)
