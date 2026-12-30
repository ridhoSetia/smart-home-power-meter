#ifndef STORAGE_H
#define STORAGE_H

#include "config.h"
#include "relay.h"

// Forward declaration
void saveSaldoToSD(double saldo);

void initSDCard() {
  SPI.begin(18, 19, 23, SD_CS_PIN);
  if (!SD.begin(SD_CS_PIN, SPI, 4000000)) {
    Serial.println(F("[SD] Gagal mount! Periksa perkabelan SPI"));
    sdCardAvailable = false;
    return;
  }
  if (SD.cardType() == CARD_NONE) {
    Serial.println(F("[SD] Kartu tidak terpasang."));
    sdCardAvailable = false;
    return;
  }

  sdCardAvailable = true;
  Serial.println(F("[SD] MicroSD Card siap 24/7!"));

  if (!SD.exists(FILE_SALDO) && SD.exists(FILE_SALDO_TMP)) {
    SD.rename(FILE_SALDO_TMP, FILE_SALDO);
  }

  if (SD.exists(FILE_SALDO)) {
    File f = SD.open(FILE_SALDO, FILE_READ);
    if (f) {
      String content = f.readStringUntil('\n');
      content.trim();
      if (content.length() > 0) {
        saldo_token_kwh = content.toDouble();
        last_saved_saldo = saldo_token_kwh;
        Serial.printf("[SD] Saldo aktif: %.6f kWh\n", saldo_token_kwh);
      }
      f.close();
    }
  } else {
    saveSaldoToSD(saldo_token_kwh);
  }

  if (!SD.exists(FILE_LOG)) {
    File logFile = SD.open(FILE_LOG, FILE_WRITE);
    if (logFile) {
      logFile.println("uptime_s,voltage,current,p_active,p_apparent,pf,saldo_kwh,runway_h,q1,q2,q3,q4");
      logFile.flush();
      logFile.close();
    }
  }
}

bool recoverSDCard() {
  SD.end();
  delay(50);
  if (SD.begin(SD_CS_PIN, SPI, 4000000)) {
    if (SD.cardType() != CARD_NONE) {
      sdCardAvailable = true;
      return true;
    }
  }
  sdCardAvailable = false;
  return false;
}

void saveSaldoToSD(double saldo) {
  saldo_token_kwh = saldo;
  last_saved_saldo = saldo;

  if (!sdCardAvailable && !recoverSDCard()) return;

  File f = SD.open(FILE_SALDO_TMP, FILE_WRITE);
  if (!f && recoverSDCard()) {
    f = SD.open(FILE_SALDO_TMP, FILE_WRITE);
  }

  if (f) {
    f.printf("%.6f\n", saldo);
    f.flush();
    f.close();

    if (SD.exists(FILE_SALDO)) {
      SD.remove(FILE_SALDO);
    }
    SD.rename(FILE_SALDO_TMP, FILE_SALDO);
  }
}

void saveBufferToSD() {
  if (!sdCardAvailable && !recoverSDCard()) return;

  File f = SD.open(FILE_BUFF_TMP, FILE_WRITE);
  if (!f && recoverSDCard()) {
    f = SD.open(FILE_BUFF_TMP, FILE_WRITE);
  }

  if (f) {
    f.write((uint8_t*)&buffer_idx, sizeof(buffer_idx));
    f.write((uint8_t*)energy_buffer_15m, sizeof(energy_buffer_15m));
    f.flush();
    f.close();

    if (SD.exists(FILE_BUFFER)) {
      SD.remove(FILE_BUFFER);
    }
    SD.rename(FILE_BUFF_TMP, FILE_BUFFER);
  }
}

bool loadBufferFromSD() {
  if (!sdCardAvailable) return false;

  if (!SD.exists(FILE_BUFFER) && SD.exists(FILE_BUFF_TMP)) {
    SD.rename(FILE_BUFF_TMP, FILE_BUFFER);
  }

  if (!SD.exists(FILE_BUFFER)) return false;

  File f = SD.open(FILE_BUFFER, FILE_READ);
  if (f) {
    size_t expectedSize = sizeof(buffer_idx) + sizeof(energy_buffer_15m);
    if (f.size() == expectedSize) {
      f.read((uint8_t*)&buffer_idx, sizeof(buffer_idx));
      f.read((uint8_t*)energy_buffer_15m, sizeof(energy_buffer_15m));
      f.close();
      return true;
    }
    f.close();
  }
  return false;
}

void wipeAllSDCardFiles() {
  if (!sdCardAvailable) return;

  if (SD.exists(FILE_SALDO)) SD.remove(FILE_SALDO);
  if (SD.exists(FILE_SALDO_TMP)) SD.remove(FILE_SALDO_TMP);
  if (SD.exists(FILE_LOG)) SD.remove(FILE_LOG);
  if (SD.exists(FILE_BUFFER)) SD.remove(FILE_BUFFER);
  if (SD.exists(FILE_BUFF_TMP)) SD.remove(FILE_BUFF_TMP);

  saldo_token_kwh = 0.0;
  last_saved_saldo = 0.0;
  for (int i = 0; i < BUFFER_SIZE; i++) {
    energy_buffer_15m[i] = 0.0f;
  }

  saveSaldoToSD(0.0);

  if (is_relay_on) {
    setRelay(false);
  }

  File logFile = SD.open(FILE_LOG, FILE_WRITE);
  if (logFile) {
    logFile.println("uptime_s,voltage,current,p_active,p_apparent,pf,saldo_kwh,runway_h,q1,q2,q3,q4");
    logFile.flush();
    logFile.close();
  }
}

void logTelemetryToSD() {
  if (!sdCardAvailable && !recoverSDCard()) return;

  File logFile = SD.open(FILE_LOG, FILE_APPEND);
  if (!logFile && recoverSDCard()) {
    logFile = SD.open(FILE_LOG, FILE_APPEND);
  }

  if (logFile) {
    logFile.printf("%lu,%.2f,%.3f,%.2f,%.2f,%.2f,%.6f,%.2f,%.3f,%.3f,%.3f,%.3f\n",
                   millis() / 1000,
                   v_rms_stable, i_rms_stable, p_active_stable, p_apparent_stable, power_factor * 100.0f,
                   saldo_token_kwh, token_runway_hours,
                   predicted_q[0], predicted_q[1], predicted_q[2], predicted_q[3]);
    logFile.flush();
    logFile.close();
  }
}

#endif
