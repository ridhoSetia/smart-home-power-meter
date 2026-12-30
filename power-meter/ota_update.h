#ifndef OTA_UPDATE_H
#define OTA_UPDATE_H

#include "config.h"
#include <ArduinoOTA.h>
#include <esp_task_wdt.h>
#include "display.h"

void initOTA() {
  ArduinoOTA.setHostname("power-meter-esp32");

  ArduinoOTA.onStart([]() {
    // Pastikan OTA stabil: matikan WiFi sleep, putus MQTT, dan lepas WDT sementara
    WiFi.setSleep(false);
    if (mqttClient.connected()) {
      mqttClient.disconnect();
    }
    esp_task_wdt_delete(NULL);

    String type;
    if (ArduinoOTA.getCommand() == U_FLASH) {
      type = "sketch";
    } else {  // U_SPIFFS
      type = "filesystem";
    }
    Serial.println("[OTA] Start updating " + type);
    lcdInvalidate();
    lcdPrintLine(0, "OTA UPDATE");
    lcdPrintLine(1, "Updating...");
  });

  ArduinoOTA.onEnd([]() {
    Serial.println("\n[OTA] Update selesai!");
    lcdInvalidate();
    lcdPrintLine(0, "OTA SELESAI!");
    lcdPrintLine(1, "Rebooting...");
  });

  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    if (total > 0) {
      Serial.printf("[OTA] Progress: %u%%\r\n", (progress / (total / 100)));
    }
  });

  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("[OTA] Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
    else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
    else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
    else if (error == OTA_END_ERROR) Serial.println("End Failed");

    // Pulihkan WiFi sleep & WDT jika OTA gagal
    WiFi.setSleep(true);
    esp_task_wdt_add(NULL);

    lcdInvalidate();
    lcdPrintLine(0, "OTA GAGAL!");
    lcdPrintLine(1, "Error occurred");
  });

  ArduinoOTA.begin();
  Serial.println("[OTA] OTA Server Siap.");
}

void handleOTA() {
  ArduinoOTA.handle();
}

#endif
