#pragma once
// =====================================================================
//  BattAirMonitor – zentrale Einstellungen
// ---------------------------------------------------------------------
//  Vorlage: Diese Datei nach "config.h" kopieren und dort anpassen.
//  config.h ist in .gitignore eingetragen, damit WLAN- und
//  MQTT-Zugangsdaten nicht im Repository landen.
// =====================================================================

// ------------------------------ WLAN ---------------------------------
// WLAN- und MQTT-Werte sind Standardwerte. Sie lassen sich im Webinterface
// unter "Einstellungen" ändern; die dort gespeicherten Werte haben Vorrang.
// "Auf Standard zurücksetzen" im Webinterface aktiviert wieder diese hier.
#define WIFI_SSID               "xxxxxxxx"
#define WIFI_PASSWORD           "xxxxxxxx"
#define WIFI_HOSTNAME           "battairmonitor"  // Webseite auch unter http://battairmonitor.local
#define WIFI_CONNECT_TIMEOUT_S  30                // so lange wird beim Start auf das WLAN gewartet

// Einrichtungs-Zugang: Ist das WLAN nicht erreichbar (falsches Passwort,
// Router aus), öffnet der ESP nach WIFI_CONNECT_TIMEOUT_S einen eigenen
// Access Point. Darüber ist das Webinterface unter http://192.168.4.1/
// erreichbar. Sobald das WLAN wieder verbunden ist, geht der AP aus.
#define AP_FALLBACK_ENABLED     true
#define AP_SSID                 "BattAirMonitor-Setup"
#define AP_PASSWORD             "battair123"      // mind. 8 Zeichen, "" = offenes Netz
#define AP_STA_RETRY_S          60   // bei laufendem AP: so oft das WLAN erneut versuchen

// ----------------------- MQTT / Home Assistant -----------------------
#define MQTT_ENABLED            true
#define MQTT_BROKER             "192.168.178.21"  // IP oder Hostname des Brokers
#define MQTT_PORT               1883
#define MQTT_USERNAME           "xxx"             // leer lassen ("") für Broker ohne Login
#define MQTT_PASSWORD           "xxx"

#define HA_DEVICE_NAME          "BattAirMonitor"
#define HA_DEVICE_MANUFACTURER  "BattAir"
#define HA_DEVICE_MODEL         "ModelEsp"
// Eindeutige ID des Geräts in Home Assistant. Nicht ändern, sonst legt
// HA ein neues Gerät an.
#define HA_DEVICE_ID            { 0x00, 0x10, 0xFA, 0x6E, 0x38, 0x4A }

#define HA_PUBLISH_TYPE         true   // Sensor "BatteryXn Type" anlegen (früher TYPE_ON)
#define HA_PUBLISH_CYCLES       true   // Sensor "BatteryXn Cycles" anlegen (früher CYCLE_ON)
// Einheit der Spannungssensoren. Die Werte sind Millivolt; das Original
// hat sie mit "V" beschriftet. "V" lassen, damit bestehende HA-Statistiken
// weiterlaufen, oder auf "mV" stellen, damit die Einheit stimmt.
#define HA_VOLTAGE_UNIT         "V"
// Anzahl der Akkus, die an Home Assistant gemeldet werden. ArduinoHA
// erlaubt höchstens 255 Entitäten: 5 + Akkus * (8 + TYPE + CYCLES).
// Mit beiden Optionen an sind das maximal 25 Akkus, mit beiden aus 31.
// Die Webseite zeigt immer alle Akkus (bis BLE_MAX_DEVICES).
#define HA_MAX_BATTERIES        25

// --------------------------- Betriebsart -----------------------------
// false = Dauerbetrieb: Der ESP bleibt wach, die Webseite ist immer
//         erreichbar, Abfragen laufen per Intervall oder per Knopf.
// true  = Original-Verhalten: aufwachen, scannen, an HA senden, schlafen.
//         Die Webseite ist dann nur im kurzen Wachfenster erreichbar.
#define DEEP_SLEEP_ENABLED      false

// Dauerbetrieb
#define SCAN_ON_BOOT            true   // nach dem Start sofort eine Abfrage
#define AUTO_SCAN_INTERVAL_MIN  60     // automatische Abfrage alle n Minuten, 0 = nur manuell

// Deep-Sleep-Betrieb
#define DEEP_SLEEP_TIME_S            86400  // Schlafdauer pro Zyklus (1 Tag); in HA
                                            // "Sleep Duration" = Anzahl Zyklen
#define DEEP_SLEEP_TIME_RANGETEST_S  10     // Schlafdauer im Modus "Range Test"
#define AWAKE_AFTER_SCAN_S           60     // so lange bleibt der ESP nach der Abfrage wach (Webseite)
#define DEEP_SLEEP_MAX_AWAKE_S       900    // Notbremse: spätestens dann schlafen

// ---------------------------- Webserver ------------------------------
#define WEB_ENABLED             true
#define WEB_PORT                80
#define WEB_USER                ""     // leer = kein Login. Sonst HTTP-Basic-Auth
#define WEB_PASSWORD            ""

// ------------------------------- Zeit --------------------------------
#define NTP_SERVER              "pool.ntp.org"
#define TZ_INFO                 "CET-1CEST,M3.5.0,M10.5.0/3"  // Mitteleuropa mit Sommerzeit

// --------------------------- BLE-Abfrage -----------------------------
#define BLE_SCAN_DURATION_S            60   // Suche nach BattAir-Plugs
#define BLE_SCAN_DURATION_RANGETEST_S  30   // Suche im Modus "nur Signal prüfen"
#define BLE_CONNECT_ATTEMPTS           3    // Verbindungsversuche pro Akku
#define BLE_CONNECT_TIMEOUT_S          30   // Timeout pro Verbindungsversuch
#define BLE_RETRY_DELAY_MS             2000 // Pause zwischen zwei Versuchen
#define BLE_REQUEST_DELAY_MS           1000 // Pause nach jeder der 13 Anfragen
#define BLE_TX_POWER                   ESP_PWR_LVL_P9
// Suchfenster: Der ESP sucht BLE_SCAN_WINDOW_MS lang je BLE_SCAN_INTERVAL_MS.
// Die Pausen braucht das WLAN (ein gemeinsames Funkmodul). Gleiche Werte
// = Dauersuche, dann sind WLAN und Webseite während der Suche kaum nutzbar.
#define BLE_SCAN_INTERVAL_MS           100
#define BLE_SCAN_WINDOW_MS             50
// WLAN während der Abfrage abschalten: Bluetooth bekommt dann die ganze
// Funkzeit (mehr empfangene Pakete, stabilere Verbindungen). Webseite und
// MQTT sind währenddessen nicht erreichbar. Läuft der Einrichtungs-AP,
// bleibt das WLAN an.
#define BLE_WIFI_OFF_DURING_SCAN       true
#define BLE_NAME_FILTER                "BATAIR"  // Gerätename muss das enthalten (in GROSSBUCHSTABEN angeben, Vergleich ignoriert Groß-/Kleinschreibung)
#define BLE_MAX_DEVICES                30   // Akku-Plätze im Speicher
#define BLE_LOG_ALL_DEVICES            false // Diagnose: jedes gefundene BLE-Gerät ins serielle Log

// ------------- Protokoll (nur ändern, wenn man weiß, was man tut) ------
#define BATTAIR_SERVICE_UUID         "0000ba00-0000-1000-8000-00805f9b34fb"
#define BATTAIR_CHARACTERISTIC_UUID  "0000ba01-0000-1000-8000-00805f9b34fb"
