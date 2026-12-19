#pragma once
// Webseite und JSON-API
//
//   GET  /                 Übersichtsseite
//   GET  /api/status       Status und alle Akkudaten als JSON
//   POST /api/scan         neue Abfrage starten (?mode=full | range)
//   POST /api/reset-order  gespeicherte Akku-Reihenfolge löschen
//   GET  /api/settings     WLAN-/MQTT-Einstellungen (ohne Passwörter)
//   POST /api/settings     Einstellungen speichern und neu starten
//   POST /api/settings/reset  zurück auf die Werte aus config.h, Neustart
//   POST /api/restart      Neustart
//   GET  /api/wifi-scan    WLAN-Suche (?start=1 startet sie)

namespace WebUi {
  void begin();
  void loop();
}
