#pragma once
// WLAN-Verbindung, Einrichtungs-Access-Point und mDNS.

#include <Arduino.h>

namespace Net {
  void begin();        // verbindet mit dem WLAN, startet bei Bedarf den AP
  void loop();
  bool connected();    // mit dem WLAN verbunden
  bool apActive();     // Einrichtungs-AP läuft
  int apClients();     // am AP angemeldete Geräte
  String apIp();
  // WLAN für die Bluetooth-Abfrage abschalten. false, wenn es anbleiben muss
  // (Einrichtungs-AP aktiv) oder schon aus ist.
  bool pause();
  void resume();
  bool paused();
}
