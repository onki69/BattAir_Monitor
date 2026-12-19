#pragma once
// Gemeinsame Definitionen und Zustände, die mehrere Module brauchen.

#include <Arduino.h>
#include "config.h"

#define FW_VERSION "2.1.0"

// Auswahl "Option" in Home Assistant (Reihenfolge wie im Original)
enum OptionMode : int {
  OPT_BATTERY_TYPE = 0,  // Type-Sensor zeigt den Akkutyp
  OPT_NONE         = 1,
  OPT_RANGE_TEST   = 2,  // nur scannen, Type-Sensor zeigt RSSI
  OPT_INFO         = 3,  // Type-Sensor zeigt "RSSI|Versuche"
};

// Liegen im RTC-Speicher und überleben den Deep Sleep (definiert in main.cpp)
extern int g_optionMode;
extern int g_maxSleepCount;
extern int16_t g_lapCounter;

// Sekunden bis zur nächsten automatischen Abfrage, -1 = keine geplant
int32_t appNextAutoScanInS();

// Kürzel eines Akku-Platzes wie im Original: A1, B2 … Z26, ZA27, ZB28 …
inline String slotLabel(int index) {
  String s;
  if (index < 26) {
    s += (char)('A' + index);
  } else {
    s += 'Z';
    s += (char)('A' + (index - 26) % 26);
  }
  s += String(index + 1);
  return s;
}

// Zeit seit dem Start in Sekunden
inline uint32_t uptimeS() { return millis() / 1000; }

// Aktuelle Uhrzeit, 0 solange NTP noch nicht synchronisiert ist
inline time_t epochNow() {
  time_t now = time(nullptr);
  return now > 1700000000 ? now : 0;
}
