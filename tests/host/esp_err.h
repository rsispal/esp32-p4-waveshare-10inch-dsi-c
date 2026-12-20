// Host-only sentinel values. Target builds always use ESP-IDF's esp_err.h.
#pragma once
typedef int esp_err_t;
enum { ESP_OK, ESP_ERR_INVALID_ARG, ESP_ERR_INVALID_SIZE, ESP_ERR_INVALID_RESPONSE };
