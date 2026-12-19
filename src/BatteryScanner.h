#pragma once
// BLE-Suche und Auslesen der BattAir-Plugs.
//
// Die Abfrage läuft in einem eigenen FreeRTOS-Task, damit Webserver und
// MQTT währenddessen weiterlaufen. Die Ergebnisse liegen in einem Array
// von Akku-Plätzen. Ein Platz entspricht der Position in der dauerhaft
// gespeicherten Reihenfolge, so bekommt jeder Akku in Home Assistant
// immer dieselben Sensoren.

#include <Arduino.h>
#include "AppState.h"
#include "BattAirClass.h"

struct BatteryRecord {
  bool used = false;        // Platz gehört zu einem bekannten Akku
  String name;              // Name aus der BLE-Werbung (ohne "BATAIR" und "0000")
  String address;           // BLE-MAC
  int rssi = 0;             // Signalstärke beim letzten Fund
  int attempts = 0;         // benötigte Verbindungsversuche beim letzten Auslesen
  bool seen = false;        // in der letzten Suche gefunden
  bool readOk = false;      // in der letzten Abfrage erfolgreich ausgelesen
  bool hasData = false;     // es gibt Messwerte (evtl. von einer früheren Abfrage)
  uint32_t lastReadUptimeS = 0;
  time_t lastReadEpoch = 0; // 0 = Uhrzeit unbekannt
  BattAirClass data;        // zuletzt erfolgreich gelesene Werte
};

enum class ScanState : uint8_t { Idle, Scanning, Reading };
enum class ScanMode : uint8_t { Full, RangeTest };

struct ScanStatus {
  ScanState state = ScanState::Idle;
  ScanMode mode = ScanMode::Full;
  uint32_t phaseStartMs = 0;    // Beginn der aktuellen Phase
  int currentSlot = -1;         // Akku, der gerade ausgelesen wird
  int progress = 0;             // Nummer des aktuellen Akkus in dieser Abfrage (0-basiert)
  int total = 0;                // gefundene Akkus in dieser Abfrage
  uint32_t completedScans = 0;  // zählt jede beendete Abfrage
  uint32_t lastScanEndUptimeS = 0;
  time_t lastScanEndEpoch = 0;
  int lastFound = 0;
  ScanMode lastMode = ScanMode::Full;
};

namespace Scanner {
  void begin();

  // Startet eine Abfrage. false, wenn bereits eine läuft.
  bool requestScan(ScanMode mode);
  bool busy();

  // Abstimmung mit dem WLAN, nur aus dem loop-Task aufrufen (BLE_WIFI_OFF_DURING_SCAN):
  // Die Abfrage wartet, bis das WLAN aus ist, und meldet am Ende, dass es wieder an darf.
  bool radioOffRequested(uint32_t& sinceMs);
  bool radioOnRequested();
  void radioDone();  // Umschaltung erledigt

  // Löscht die gespeicherte Akku-Reihenfolge (läuft nach einer laufenden Abfrage)
  void requestOrderReset();

  // Zugriff auf die Ergebnisse nur zwischen lock() und unlock()
  void lock();
  void unlock();
  const BatteryRecord& record(int slot);
  constexpr int slotCount() { return BLE_MAX_DEVICES; }

  ScanStatus status();  // Kopie, sperrt selbst
}
