// BattAirMonitor
// Liest BattAir-Akkuadapter per Bluetooth LE aus, meldet die Werte per MQTT
// an Home Assistant und zeigt sie auf einer Webseite an.
//
// Basis: https://github.com/christoph292/BattAirMonitorToHomeAssistant
// Einstellungen: include/config.h

#include <Arduino.h>
#include <esp_sleep.h>

#include "AppState.h"
#include "BatteryScanner.h"
#include "HaBridge.h"
#include "NetManager.h"
#include "Settings.h"
#include "WebUi.h"

// Überleben den Deep Sleep
RTC_DATA_ATTR int g_optionMode = OPT_BATTERY_TYPE;
RTC_DATA_ATTR int g_maxSleepCount = 1;  // "Sleep Duration" aus HA (Anzahl Schlafzyklen)
RTC_DATA_ATTR int g_sleepCount = 0;
RTC_DATA_ATTR int16_t g_lapCounter = 1;

namespace {

uint32_t g_seenScans = 0;     // zuletzt verarbeiteter Stand von completedScans
uint32_t g_lastScanDoneMs = 0;
ScanMode g_lastScanMode = ScanMode::Full;
bool g_anyScanDone = false;

ScanMode autoScanMode() {
  return g_optionMode == OPT_RANGE_TEST ? ScanMode::RangeTest : ScanMode::Full;
}

[[noreturn]] void goToSleep() {
  const uint64_t seconds = g_optionMode == OPT_RANGE_TEST ? DEEP_SLEEP_TIME_RANGETEST_S : DEEP_SLEEP_TIME_S;
  Serial.printf("Gehe für %llu s schlafen\n", (unsigned long long)seconds);
  esp_sleep_enable_timer_wakeup(seconds * 1000000ULL);
  Serial.flush();
  delay(200);
  esp_deep_sleep_start();
  for (;;) {}
}

// Wie im Original: Nach einem Timer-Wakeup so lange gleich wieder schlafen,
// bis die in HA eingestellte Anzahl Zyklen ("Sleep Duration") erreicht ist.
void handleWakeup() {
#if DEEP_SLEEP_ENABLED
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED && g_optionMode != OPT_RANGE_TEST) {
    if (g_sleepCount < g_maxSleepCount - 1) {
      g_sleepCount++;
      Serial.printf("Schlafzyklus %d von %d\n", g_sleepCount + 1, g_maxSleepCount);
      goToSleep();
    }
    g_sleepCount = 0;
  }
#endif
}

}  // namespace

int32_t appNextAutoScanInS() {
#if DEEP_SLEEP_ENABLED
  return -1;
#else
  if (AUTO_SCAN_INTERVAL_MIN <= 0 || Scanner::busy()) return -1;
  const uint32_t base = g_anyScanDone ? g_lastScanDoneMs : 0;
  const int32_t due = (int32_t)(base + AUTO_SCAN_INTERVAL_MIN * 60000UL - millis());
  return due > 0 ? due / 1000 : 0;
#endif
}

void setup() {
  Serial.begin(115200);
  delay(200);
  handleWakeup();

  Serial.printf("\nBattAirMonitor %s (%s)\n", FW_VERSION, DEEP_SLEEP_ENABLED ? "Deep Sleep" : "Dauerbetrieb");

  Settings::load();
#ifdef DIAG_NO_WIFI
  Serial.println("DIAG: WLAN abgeschaltet");
#else
  Net::begin();
#endif

  Scanner::begin();
#ifndef DIAG_NO_WIFI
  Ha::begin();
  WebUi::begin();
#endif

  if (DEEP_SLEEP_ENABLED || SCAN_ON_BOOT) {
    Scanner::requestScan(autoScanMode());
  } else {
    // erste automatische Abfrage erst nach Ablauf des Intervalls
    g_anyScanDone = true;
    g_lastScanDoneMs = millis();
  }
}

void loop() {
#ifndef DIAG_NO_WIFI
  Net::loop();
  WebUi::loop();
  Ha::loop();
#endif

  // WLAN während der Bluetooth-Abfrage ab- und danach wieder einschalten.
  // 1,5 s Verzögerung, damit die Antwort an die Webseite noch rausgeht.
  uint32_t radioReqMs;
  if (Scanner::radioOffRequested(radioReqMs) && millis() - radioReqMs > 1500) {
    Net::pause();
    Scanner::radioDone();
  }
  if (Scanner::radioOnRequested()) {
    Net::resume();
    Scanner::radioDone();
  }

  // Abfrage fertig -> Zähler erhöhen und an HA senden
  const ScanStatus st = Scanner::status();
  if (st.completedScans != g_seenScans) {
    g_seenScans = st.completedScans;
    g_lastScanDoneMs = millis();
    g_lastScanMode = st.lastMode;
    g_anyScanDone = true;
    g_lapCounter = g_lapCounter >= 1000 ? 1 : g_lapCounter + 1;
    Ha::requestPublish();
  }

#if DEEP_SLEEP_ENABLED
  // Solange jemand am Einrichtungs-AP angemeldet ist, nicht schlafen
  if (Net::apClients() > 0) {
    // nichts tun; DEEP_SLEEP_MAX_AWAKE_S gilt in diesem Fall nicht
  } else if (g_seenScans > 0 && !Scanner::busy()) {
    const uint32_t awake = millis() - g_lastScanDoneMs;
    const uint32_t minAwakeMs = g_lastScanMode == ScanMode::RangeTest ? 5000UL : AWAKE_AFTER_SCAN_S * 1000UL;
    const bool published = Ha::publishedSince(g_lastScanDoneMs);
    // gesendet und Wachfenster vorbei, oder MQTT nicht erreichbar -> 60 s später trotzdem schlafen
    if ((published && awake >= minAwakeMs) || awake >= minAwakeMs + 60000UL) goToSleep();
  }
  if (Net::apClients() == 0 && millis() > DEEP_SLEEP_MAX_AWAKE_S * 1000UL) goToSleep();
#else
  if (appNextAutoScanInS() == 0) {
    if (Scanner::requestScan(autoScanMode())) {
      Serial.println("Automatische Abfrage gestartet");
    }
  }
#endif

  delay(2);
}
