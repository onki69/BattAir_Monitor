#pragma once
// Zur Laufzeit änderbare Einstellungen (WLAN, MQTT).
//
// Die Werte liegen im NVS und werden über das Webinterface geändert.
// Solange dort nichts gespeichert ist, gelten die Standardwerte aus config.h.
// Änderungen werden erst nach einem Neustart wirksam.

#include <Arduino.h>

struct AppSettings {
  String wifiSsid;
  String wifiPassword;
  String hostname;
  bool mqttEnabled = true;
  String mqttBroker;
  uint16_t mqttPort = 1883;
  String mqttUser;
  String mqttPassword;
};

namespace Settings {
  void load();
  // Gilt bis zum nächsten Neustart unverändert: ArduinoHA und WiFi
  // halten Zeiger auf diese Strings.
  const AppSettings& get();
  bool save(const AppSettings& s);  // nur ins NVS, wirksam nach Neustart
  void resetToDefaults();           // NVS-Einträge löschen -> config.h gilt
  bool stored();                    // wurden Einstellungen im Webinterface gespeichert?

  // Prüft die Werte. Liefert eine Fehlermeldung oder "" wenn alles passt.
  String validate(const AppSettings& s);
}
