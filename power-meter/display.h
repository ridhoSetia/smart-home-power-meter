#ifndef DISPLAY_H
#define DISPLAY_H

#include "config.h"

// Cache isi layar LCD agar tidak berkedip
static char lcdCache[LCD_ROWS][LCD_COLS + 1];
static unsigned long lastLcdReinit = 0;
static bool lcdReinitPending = false;
static unsigned long lcdReinitRequestedAt = 0;
static unsigned long lcdReinitDelayMs = 0;

void lcdInvalidate() {
  memset(lcdCache, 0, sizeof(lcdCache));
}

void scheduleLcdReinit(unsigned long delayMs) {
  lcdReinitPending = true;
  lcdReinitRequestedAt = millis();
  lcdReinitDelayMs = delayMs;
}

void reinitLCD() {
  lcd.init();
  Wire.setClock(LCD_I2C_CLOCK_HZ);
  lcd.backlight();
  lcd.createChar(1, charEnter);
  lcd.createChar(2, charBackspace);
  lcdInvalidate();
  lastLcdReinit = millis();
  lcdReinitPending = false;
}

void lcdPrintLine(uint8_t row, const char* text) {
  if (row >= LCD_ROWS) return;

  char buf[LCD_COLS + 1];
  snprintf(buf, sizeof(buf), "%-16.16s", text);

  if (strcmp(buf, lcdCache[row]) != 0) {
    lcd.setCursor(0, row);
    lcd.print(buf);
    strcpy(lcdCache[row], buf);
  }
}

void lcdPrintLine(uint8_t row, const String& text) {
  lcdPrintLine(row, text.c_str());
}

bool getTimeNonBlocking(struct tm* ti) {
  time_t t = time(nullptr);
  if (t < 1700000000) return false;
  localtime_r(&t, ti);
  return true;
}

void updateLCD() {
  unsigned long now = millis();

  bool periodicReinitDue = (now - lastLcdReinit >= LCD_REINIT_INTERVAL_MS);
  bool scheduledReinitDue = lcdReinitPending && (now - lcdReinitRequestedAt >= lcdReinitDelayMs);
  if (periodicReinitDue || scheduledReinitDue) {
    reinitLCD();
  }

  unsigned long pageInterval = LCD_PAGE_INTERVAL_MS;
  if (lcd_page == 1 || lcd_page == 2) {
    pageInterval = 3000;
  } else if (lcd_page >= 4) {
    pageInterval = 1000;
  }

  if (now - prevPageSwitch >= pageInterval) {
    prevPageSwitch = now;
    lcd_page = (lcd_page + 1) % LCD_PAGE_COUNT;
    lcdInvalidate();
  }

  char l1[40], l2[40];

  switch (lcd_page) {
    case 0:
      snprintf(l1, sizeof(l1), "Voltase:%3.1fV", v_rms_stable);
      snprintf(l2, sizeof(l2), "Arus   :%3.3fA", i_rms_stable);
      break;

    case 1:
      snprintf(l1, sizeof(l1), "Aktif:%1.1fW", p_active_stable);
      snprintf(l2, sizeof(l2), "Semu:%1.1fVA", p_apparent_stable);
      break;

    case 2:
      snprintf(l1, sizeof(l1), "Faktor Daya:%3.2f", power_factor);
      snprintf(l2, sizeof(l2), "Beban:%s", (i_rms_stable > 0.0f) ? "AKTIF" : "KOSONG");
      break;

    case 3:
      if (saldo_token_kwh < 1000.0) {
        snprintf(l1, sizeof(l1), "Saldo:%3.2f kWh", (float)saldo_token_kwh);
      } else {
        snprintf(l1, sizeof(l1), "Saldo:%3.0f kWh", (float)saldo_token_kwh);
      }
      snprintf(l2, sizeof(l2), "Sisa:%6.2f Jam", token_runway_hours);
      break;  

    default:
      {
        struct tm ti;
        if (getTimeNonBlocking(&ti)) {
          snprintf(l1, sizeof(l1), "%02d/%02d %02d:%02d:%02d",
                   ti.tm_mday, ti.tm_mon + 1, ti.tm_hour, ti.tm_min, ti.tm_sec);
        } else {
          snprintf(l1, sizeof(l1), "Jam: belum sync");
        }
        snprintf(l2, sizeof(l2), "SD:%s W:%s M:%s",
                 sdCardAvailable ? "OK" : "--",
                 (WiFi.status() == WL_CONNECTED) ? "OK" : "--",
                 mqttClient.connected() ? "OK" : "--");
        break;
      }
  }

  lcdPrintLine(0, l1);
  lcdPrintLine(1, l2);
}

#endif
