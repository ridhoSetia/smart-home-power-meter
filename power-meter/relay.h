#ifndef RELAY_H
#define RELAY_H

#include "config.h"

void relayHardwareOff() {
  digitalWrite(PIN_RELAY, RELAY_OFF);
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, RELAY_OFF);
  is_relay_on = false;
}

bool loadRelayStateFromSD() {
  if (!sdCardAvailable) return false;

  if (SD.exists(FILE_RELAY)) {
    File f = SD.open(FILE_RELAY, FILE_READ);
    if (f) {
      String stateStr = f.readStringUntil('\n');
      stateStr.trim();
      f.close();
      if (stateStr == "1") {
        return true;
      }
      return false;
    }
  }
  return false;
}

void saveRelayStateToSD(bool state) {
  if (!sdCardAvailable) return;

  if (SD.exists(FILE_RELAY)) {
    SD.remove(FILE_RELAY);
  }
  File f = SD.open(FILE_RELAY, FILE_WRITE);
  if (f) {
    f.println(state ? "1" : "0");
    f.flush();
    f.close();
  }
}

void setRelay(bool state) {
  is_relay_on = state;
  digitalWrite(PIN_RELAY, state ? RELAY_ON : RELAY_OFF);
  saveRelayStateToSD(state);
  scheduleLcdReinit(150);
  Serial.printf("[RELAY] Status: %s (Tersimpan di SD)\n", state ? "ON" : "OFF");
}

#endif
