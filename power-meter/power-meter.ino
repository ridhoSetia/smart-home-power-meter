#include "config.h"
#include "relay.h"
#include "storage.h"
#include "display.h"
#include "sensor.h"
#include "ml_helper.h"
#include "network.h"
#include "ota_update.h"
#include "wdt_helper.h"
#include "telnet_log.h"

// ================= DEFINISI VARIABEL GLOBAL =================
bool is_relay_on = false;
const char* FILE_RELAY = "/relay_state.txt";
const char* FILE_SALDO = "/saldo.txt";
const char* FILE_SALDO_TMP = "/saldo.tmp";
const char* FILE_LOG = "/energy_log.csv";
const char* FILE_BUFFER = "/buffer_history.dat";
const char* FILE_BUFF_TMP = "/buffer_history.tmp";

LiquidCrystal_I2C lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS);

String mqttClientId = "ESP32_JAIRU_ELEVATE2026";
WiFiClientSecure espClient;
PubSubClient mqttClient(espClient);

float v_rms = 0.0f, i_rms = 0.0f, p_active = 0.0f, p_apparent = 0.0f, power_factor = 0.0f;
float v_rms_stable = 0.0f, i_rms_stable = 0.0f, p_active_stable = 0.0f, p_apparent_stable = 0.0f;

int raw_v_arr[MAX_SAMPLES];
int raw_i_arr[MAX_SAMPLES];

double saldo_token_kwh = 20.0;
double last_saved_saldo = 20.0;
double current_interval_kwh = 0.0;
float token_runway_hours = 999.0f;

float energy_buffer_15m[BUFFER_SIZE] = { 0.0f };
int buffer_idx = 0;
float predicted_q[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
bool is_ml_warmed_up = false;

bool sdCardAvailable = false;
uint8_t lcd_page = 0;
unsigned long prevPageSwitch = 0;

// Timer Non-Blocking
unsigned long prevSecTime = 0;
unsigned long prevMqttSendTime = 0;
unsigned long prevSdLogTime = 0;
unsigned long prevInterval15m = 0;
unsigned long prevWifiRetry = 0;
unsigned long prevMqttRetry = 0;
unsigned long prevLcdRefresh = 0;
unsigned long prevSaldoPeriodicSave = 0;

// ================= KONFIGURASI WIFI & HIVEMQ =================
const char* WIFI_SSID = WIFI_SSID_DEFAULT;
const char* WIFI_PASSWORD = WIFI_PASSWORD_DEFAULT;
const char* MQTT_BROKER = MQTT_HOST_DEFAULT;
const int MQTT_PORT = MQTT_PORT_DEFAULT;
const char* MQTT_TOPIC_PUB = "jairu/powermeter/telemetry";
const char* MQTT_TOPIC_SUB = "jairu/powermeter/relay/control";
const char* MQTT_TOPIC_CONTROL = "jairu/powermeter/control";

const char* NTP_SERVER = "pool.ntp.org";
const long GMT_OFFSET_SEC = 8 * 3600;  // WITA (UTC+8)
const int DAYLIGHT_OFFSET_SEC = 0;

// Custom Characters
byte charEnter[8] = { 0b00001, 0b00001, 0b00101, 0b01001, 0b11111, 0b01000, 0b00100, 0b00000 };
byte charBackspace[8] = { 0b00000, 0b00100, 0b01100, 0b11111, 0b01100, 0b00100, 0b00000, 0b00000 };

// ================= SETUP =================
void setup() {
  relayHardwareOff();

  // Optimasi suhu & daya: turunkan clock CPU dari 240 MHz ke 160 MHz
  setCpuFrequencyMhz(160);

  Serial.begin(115200);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

  lcd.createChar(1, charEnter);
  lcd.createChar(2, charBackspace);

  lcd.clear();
  lcdInvalidate();
  lcdPrintLine(0, "BOOTING SYSTEM..");
  lcdPrintLine(1, "Mohon tunggu...");

  initSDCard();

  bool lastState = loadRelayStateFromSD();

  if (saldo_token_kwh <= 0.0) {
    lastState = false;
  }

  if (lastState) {
    is_relay_on = true;
    digitalWrite(PIN_RELAY, RELAY_ON);
  } else {
    is_relay_on = false;
    digitalWrite(PIN_RELAY, RELAY_OFF);
  }
  Serial.printf("[RELAY] Inisialisasi Boot: %s\n", lastState ? "ON" : "OFF");

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  WiFi.setTxPower(WIFI_POWER_15dBm);  // Jarak dekat ke router: lebih adem & hemat daya

  configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_SERVER);

  // Nonaktifkan verifikasi sertifikat SSL/TLS agar praktis di ESP32 (atau gunakan setCACert jika punya root CA)
  espClient.setInsecure();

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setBufferSize(512);
  mqttClient.setSocketTimeout(2);

  calculateACMetricsPresisi();
  v_rms_stable = v_rms;
  i_rms_stable = i_rms;
  p_active_stable = p_active;
  p_apparent_stable = p_apparent;

  if (loadBufferFromSD()) {
    is_ml_warmed_up = true;
    float features[8];
    build_features(features);
    tinyml_predict(features, predicted_q);
  } else {
    warmupTinyMLWithCurrentLoad();
  }

  prevPageSwitch = millis();

  initOTA();
  initTelnetLog();
  initWDT();
}

// ================= LOOP UTAMA =================
void loop() {
  unsigned long currentMillis = millis();

  // Reset Watchdog Timer setiap putaran loop
  resetWDT();

  handleWiFi();
  handleMQTT();
  handleOTA();
  handleTelnetLog();

  // 1. Metrologi & Riemann Sum Pemotongan Saldo (Tiap 1 Detik)
  if (currentMillis - prevSecTime >= 1000) {
    double dt_s = (double)(currentMillis - prevSecTime) / 1000.0;
    prevSecTime = currentMillis;

    calculateACMetricsPresisi();

    if (v_rms_stable == 0.0f) {
      v_rms_stable = v_rms;
    } else if (v_rms > 30.0f) {
      v_rms_stable = (0.85f * v_rms_stable) + (0.15f * v_rms);
    } else {
      v_rms_stable = 0.0f;
    }

    if (i_rms == 0.0f) {
      i_rms_stable = 0.0f;
      p_active_stable = 0.0f;
      p_apparent_stable = 0.0f;
      power_factor = 0.0f;
    } else {
      if (i_rms_stable == 0.0f) {
        i_rms_stable = i_rms;
        p_active_stable = p_active;
        p_apparent_stable = p_apparent;
      }
      i_rms_stable = (0.75f * i_rms_stable) + (0.25f * i_rms);
      p_active_stable = (0.75f * p_active_stable) + (0.25f * p_active);
      p_apparent_stable = (0.75f * p_apparent_stable) + (0.25f * p_apparent);

      if (p_apparent_stable > 0.5f && i_rms_stable > NO_LOAD_CURRENT_THRESHOLD) {
        float pf_calc = p_active_stable / p_apparent_stable;
        if (pf_calc > 1.0f) pf_calc = 1.0f;
        power_factor = pf_calc;
      } else {
        power_factor = 0.0f;
      }
    }

    if (!is_ml_warmed_up && p_active_stable > 0.1f) {
      warmupTinyMLWithCurrentLoad();
    }

    double delta_kwh = ((double)p_active_stable * dt_s) / 3600000.0;
    saldo_token_kwh -= delta_kwh;
    if (saldo_token_kwh < 0.0) saldo_token_kwh = 0.0;
    current_interval_kwh += delta_kwh;

    if (saldo_token_kwh <= 0.0 && is_relay_on) {
      setRelay(false);
    }

    bool delta_threshold_reached = (fabs(last_saved_saldo - saldo_token_kwh) >= 0.01);
    bool periodic_save_due = (currentMillis - prevSaldoPeriodicSave >= 300000 && delta_kwh > 0.0);

    if (delta_threshold_reached || periodic_save_due) {
      prevSaldoPeriodicSave = currentMillis;
      saveSaldoToSD(saldo_token_kwh);
    }

    float avg_kw = (predicted_q[0] > 0.01f) ? (predicted_q[0] / 6.0f) : (p_active_stable / 1000.0f);
    if (avg_kw > 0.005f) {
      token_runway_hours = (float)(saldo_token_kwh / avg_kw);
    } else {
      token_runway_hours = 999.0f;
    }
  }

  // 2. Refresh Layar LCD (Tiap 200 ms)
  if (currentMillis - prevLcdRefresh >= 200) {
    prevLcdRefresh = currentMillis;
    updateLCD();
  }

  // 3. Pencatatan Log MicroSD (30 Detik)
  if (currentMillis - prevSdLogTime >= 30000) {
    prevSdLogTime = currentMillis;
    logTelemetryToSD();
  }

  // 4. Publikasi MQTT 24/7 (Hybrid: tiap 5 detik ATAU instan saat perubahan signifikan)
  static float last_pub_power = -100.0f;
  static bool last_pub_relay = is_relay_on;
  bool power_changed = (fabs(p_active_stable - last_pub_power) >= 15.0f);
  bool relay_changed = (is_relay_on != last_pub_relay);
  bool interval_due = (currentMillis - prevMqttSendTime >= 5000);
  bool min_cooldown_ok = (currentMillis - prevMqttSendTime >= 1000);

  if (interval_due || ((power_changed || relay_changed) && min_cooldown_ok)) {
    prevMqttSendTime = currentMillis;
    last_pub_power = p_active_stable;
    last_pub_relay = is_relay_on;
    publishTelemetry();
  }

  // 5. Inferensi TinyML 15-Menitan
  if (currentMillis - prevInterval15m >= INTERVAL_15M) {
    prevInterval15m = currentMillis;

    buffer_idx = (buffer_idx + 1) % BUFFER_SIZE;
    energy_buffer_15m[buffer_idx] = (float)current_interval_kwh;
    current_interval_kwh = 0.0;

    saveBufferToSD();

    float features[8];
    build_features(features);
    tinyml_predict(features, predicted_q);

    logTelemetryToSD();
  }

  // Beri jeda kecil agar CPU tidak busy-polling 100% terus-menerus
  delay(2);
}
