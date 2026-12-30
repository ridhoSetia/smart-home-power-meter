#ifndef TELNET_LOG_H
#define TELNET_LOG_H

#include <WiFi.h>
#include <stdarg.h>

static WiFiServer telnetServer(23);
static WiFiClient telnetClient;

inline void initTelnetLog() {
  telnetServer.begin();
  telnetServer.setNoDelay(true);
  Serial.println(F("[TELNET] Log server aktif di port 23"));
}

inline void handleTelnetLog() {
  if (telnetServer.hasClient()) {
    if (!telnetClient || !telnetClient.connected()) {
      if (telnetClient) telnetClient.stop();
      telnetClient = telnetServer.available();
      if (telnetClient) {
        telnetClient.println("=== ESP32 JAIRU Remote Serial Log ===");
        telnetClient.printf("IP: %s | RSSI: %d dBm | FreeHeap: %u\n",
                            WiFi.localIP().toString().c_str(),
                            WiFi.RSSI(),
                            ESP.getFreeHeap());
        telnetClient.println("=====================================");
      }
    } else {
      // Tolak/tutup koneksi tambahan agar tetap ringan
      WiFiClient extra = telnetServer.available();
      extra.println("Busy: client lain sedang terhubung.");
      extra.stop();
    }
  }
}

inline void telnetPrintln(const char* msg) {
  Serial.println(msg);
  if (telnetClient && telnetClient.connected()) {
    telnetClient.println(msg);
  }
}

inline void telnetPrintf(const char* fmt, ...) {
  char buf[256];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);

  Serial.print(buf);
  if (telnetClient && telnetClient.connected()) {
    telnetClient.print(buf);
  }
}

#endif
