#ifndef NETWORK_H
#define NETWORK_H

#include "config.h"
#include "ml_helper.h"
#include "display.h"
#include "relay.h"
#include "storage.h"
#include "telnet_log.h"
#include <WiFiClientSecure.h>
#include "secrets.h"

void handleWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  if (millis() - prevWifiRetry >= 5000) {
    prevWifiRetry = millis();
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
}

void handleMQTT() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (mqttClient.connected()) {
    mqttClient.loop();
    return;
  }
  if (millis() - prevMqttRetry >= 5000) {
    prevMqttRetry = millis();
    
    if (mqttClient.connect(mqttClientId.c_str(), MQTT_USER_DEFAULT, MQTT_PASS_DEFAULT)) {
      mqttClient.subscribe(MQTT_TOPIC_SUB);
      mqttClient.subscribe(MQTT_TOPIC_CONTROL);
      telnetPrintf("[MQTT] Terhubung aman via TLS ke HiveMQ Cloud: %s\n", MQTT_HOST_DEFAULT);
      telnetPrintf("[MQTT] Subscribed to: %s & %s\n", MQTT_TOPIC_SUB, MQTT_TOPIC_CONTROL);

      if (predicted_q[0] == 0.0f && predicted_q[3] == 0.0f) {
        float features[8];
        build_features(features);
        tinyml_predict(features, predicted_q);
      }
    } else {
      telnetPrintf("[MQTT] Gagal connect, state=%d\n", mqttClient.state());
    }
  }
}

void publishTelemetry() {
  if (!mqttClient.connected()) return;

  struct tm timeinfo;
  char time_str[25] = "";

  if (getTimeNonBlocking(&timeinfo)) {
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", &timeinfo);
  }

  char payload[450];
  snprintf(payload, sizeof(payload),
           "{\"timestamp\":\"%s\","
           "\"voltage\":%.2f,\"current\":%.3f,\"power\":%.2f,\"apparent_power\":%.2f,\"pf\":%.2f,"
           "\"saldo_kwh\":%.6f,\"runway_hours\":%.2f,"
           "\"q1\":%.3f,\"q2\":%.3f,\"q3\":%.3f,\"q4\":%.3f}",
           time_str,
           v_rms_stable, i_rms_stable, p_active_stable, p_apparent_stable, power_factor * 100.0f,
           saldo_token_kwh, token_runway_hours,
           predicted_q[0], predicted_q[1], predicted_q[2], predicted_q[3]);

  mqttClient.publish(MQTT_TOPIC_PUB, payload);
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  message.trim();
  message.toUpperCase();

  telnetPrintf("[MQTT SUB] Topik: %s | Pesan: %s\n", topic, message.c_str());

  if (String(topic) == MQTT_TOPIC_SUB) {
    if (message == "ON" || message == "1") {
      if (saldo_token_kwh > 0.0) {
        setRelay(true);
      }
    } else if (message == "OFF" || message == "0") {
      setRelay(false);
    }
  } else if (String(topic) == MQTT_TOPIC_CONTROL) {
    if (message.startsWith("TOPUP:")) {
      double amount = message.substring(6).toDouble();
      if (amount > 0.0) {
        saldo_token_kwh += amount;
        saveSaldoToSD(saldo_token_kwh);
        telnetPrintf("[SALDO] Top-up +%.2f kWh -> Saldo baru: %.6f kWh\n", amount, saldo_token_kwh);
        publishTelemetry();
      }
    } else if (message.startsWith("DEDUCT:")) {
      double amount = message.substring(7).toDouble();
      if (amount > 0.0) {
        saldo_token_kwh -= amount;
        if (saldo_token_kwh < 0.0) saldo_token_kwh = 0.0;
        saveSaldoToSD(saldo_token_kwh);
        if (saldo_token_kwh <= 0.0 && is_relay_on) {
          setRelay(false);
        }
        telnetPrintf("[SALDO] Kurangi -%.2f kWh -> Saldo baru: %.6f kWh\n", amount, saldo_token_kwh);
        publishTelemetry();
      }
    } else if (message == "RESET_SALDO") {
      saldo_token_kwh = 0.0;
      saveSaldoToSD(0.0);
      if (is_relay_on) {
        setRelay(false);
      }
      telnetPrintln("[SALDO] Reset saldo ke 0.000000 kWh");
      publishTelemetry();
    }
  }
}

#endif
