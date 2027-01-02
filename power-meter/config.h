#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <time.h>
#include <math.h>
#include "FS.h"
#include "SD.h"
#include "SPI.h"
#include "tinyml_inference.h"

// ================= KONTROL RELAY (PIN 4) =================
#define PIN_RELAY 4
#define RELAY_ON LOW
#define RELAY_OFF HIGH

// ================= LCD 16x2 I2C (SDA: GPIO 21, SCL: GPIO 22) =================
#define LCD_I2C_ADDR 0x27
#define LCD_COLS 16
#define LCD_ROWS 2

#define LCD_PAGE_COUNT 5
#define LCD_PAGE_INTERVAL_MS 6000
#define LCD_REINIT_INTERVAL_MS 60000
#define LCD_I2C_CLOCK_HZ 50000

// ================= MICRO SD CARD (VSPI: CS=5, MOSI=23, MISO=19, SCK=18) =================
#define SD_CS_PIN 5

// ================= KONFIGURASI WIFI & HIVEMQ =================
extern const char* WIFI_SSID;
extern const char* WIFI_PASSWORD;
extern const char* MQTT_BROKER;
extern const int MQTT_PORT;
extern const char* MQTT_TOPIC_PUB;
extern const char* MQTT_TOPIC_SUB;
extern const char* MQTT_TOPIC_CONTROL;

extern const char* NTP_SERVER;
extern const long GMT_OFFSET_SEC;
extern const int DAYLIGHT_OFFSET_SEC;

// ================= PIN SENSOR ADC1 =================
#define PIN_VOLTAGE 35
#define PIN_CURRENT 34
#define SAMPLING_PERIOD_MS 200
#define MAX_SAMPLES 400

#define V_CAL 5627.01f
#define I_CAL 266.77f
#define PHASE_SAMPLE_SHIFT -1
#define FINE_PHASE_TUNE 0.00f
#define NO_LOAD_CURRENT_THRESHOLD 0.015f
#define NO_LOAD_POWER_THRESHOLD 0.15f

#define BUFFER_SIZE 96
#define INTERVAL_15M 900000

// ================= VARIABEL GLOBAL (EXTERN) =================
extern bool is_relay_on;
extern const char* FILE_RELAY;
extern const char* FILE_SALDO;
extern const char* FILE_SALDO_TMP;
extern const char* FILE_LOG;
extern const char* FILE_BUFFER;
extern const char* FILE_BUFF_TMP;

extern LiquidCrystal_I2C lcd;
extern byte charEnter[8];
extern byte charBackspace[8];
void scheduleLcdReinit(unsigned long delayMs = 150);

extern String mqttClientId;
extern WiFiClientSecure espClient;
extern PubSubClient mqttClient;

extern float v_rms, i_rms, p_active, p_apparent, power_factor;
extern float v_rms_stable, i_rms_stable, p_active_stable, p_apparent_stable;

extern int raw_v_arr[400];
extern int raw_i_arr[400];

extern double saldo_token_kwh;
extern double last_saved_saldo;
extern double current_interval_kwh;
extern float token_runway_hours;

extern float energy_buffer_15m[96];
extern int buffer_idx;
extern float predicted_q[4];
extern bool is_ml_warmed_up;

extern bool sdCardAvailable;
extern uint8_t lcd_page;
extern unsigned long prevPageSwitch;

// Timer non-blocking
extern unsigned long prevSecTime;
extern unsigned long prevMqttSendTime;
extern unsigned long prevSdLogTime;
extern unsigned long prevInterval15m;
extern unsigned long prevWifiRetry;
extern unsigned long prevMqttRetry;
extern unsigned long prevLcdRefresh;
extern unsigned long prevSaldoPeriodicSave;

#endif
