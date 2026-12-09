// ESP-IDF NVS init for the TC002 daemon: settings live in a JSON file (Preferences.h), nothing to initialise
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERR_NVS_NO_FREE_PAGES 0x110d
#define ESP_ERR_NVS_NEW_VERSION_FOUND 0x1110

inline esp_err_t nvs_flash_init() { return ESP_OK; }
inline esp_err_t nvs_flash_erase() { return ESP_OK; }
