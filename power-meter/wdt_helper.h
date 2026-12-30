#ifndef WDT_HELPER_H
#define WDT_HELPER_H

#include "config.h"
#include <esp_task_wdt.h>

#define WDT_TIMEOUT_SECONDS 10

void initWDT() {
  // Kompatibel dengan ESP32 Core v3.x (menggunakan struct esp_task_wdt_config_t)
  esp_task_wdt_config_t twdt_config = {
    .timeout_ms = WDT_TIMEOUT_SECONDS * 1000,
    .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
    .trigger_panic = true
  };
  
  esp_err_t err = esp_task_wdt_init(&twdt_config);
  if (err == ESP_OK) {
    Serial.println("[WDT] Watchdog Timer aktif (10 detik timeout).");
  } else {
    Serial.printf("[WDT] Gagal inisialisasi WDT: %d\n", err);
  }
  
  esp_task_wdt_add(NULL);
}

void resetWDT() {
  esp_task_wdt_reset();
}

#endif
