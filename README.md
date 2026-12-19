# BattAirMonitor

Liest BattAir-Akkuadapter per Bluetooth LE mit einem ESP32 aus, meldet die Daten per MQTT an Home Assistant und zeigt sie auf einer eigenen Webseite an.

Basis ist [christoph292/BattAirMonitorToHomeAssistant](https://github.com/christoph292/BattAirMonitorToHomeAssistant) (AGPL-3.0). Das BLE-Protokoll und die Home-Assistant-Entitäten sind unverändert übernommen. Ein bestehendes HA-Gerät „BattAirMonitor“ und die gespeicherte Akku-Reihenfolge bleiben nach dem Update erhalten.

## Neu gegenüber dem Original

- **Webserver** unter `http://battairmonitor.local/` (bzw. der IP des ESP):
  - Karten- und Tabellenansicht aller bekannten Akkus mit Gesamtspannung, Zellspannungen als Balken, Zellendrift (Δ mV), Zyklen, Temperatur und Signalstärke
  - aufklappbare Abschnitte: Statistik & Fehler, Benutzer-Einstellungen, Hersteller-Parameter, Hardware & Firmware, Echtzeit-Rohwerte
  - Filter „OK“ / „Probleme“ (nicht erreichbar oder Drift ≥ 30 mV), sortierbare Tabelle
  - Knöpfe **Neue Abfrage starten**, **Nur Signal prüfen** (Range-Test ohne Verbindung) und **Reihenfolge zurücksetzen**
  - Fortschrittsanzeige während Suche und Auslesen
  - **Einstellungen**: WLAN (mit Netzwerksuche), Hostname und MQTT direkt im Browser ändern
- **Einrichtungs-Zugang**: Ist das WLAN nicht erreichbar, öffnet der ESP den Access Point `BattAirMonitor-Setup` (Passwort `battair123`). Das Webinterface ist dann unter `http://192.168.4.1/` erreichbar, die meisten Handys öffnen es automatisch.
- **Alle Einstellungen in einer Datei**: `include/config.h`
- **Dauerbetrieb** (Standard): Der ESP bleibt wach und fragt die Akkus in einem einstellbaren Intervall und auf Knopfdruck ab. Das Original-Verhalten mit Deep Sleep lässt sich per `DEEP_SLEEP_ENABLED` wieder einschalten.
- Die Abfrage läuft in einem eigenen Task, die Webseite bleibt währenddessen bedienbar.
- Bei einem Akku mit unvollständigen Antworten wird die Verbindung erneut versucht.
- Code aufgeräumt: Die 30 kopierten Blöcke pro Akku sind jetzt eine Schleife.
- Fehler behoben: Pufferüberlauf beim Lesen des BLE-Namens, Absturz bei mehr als 30 Akkus, nicht initialisierte Messwerte, BLE-Clients wurden nie freigegeben.

## Benötigt

- ESP32-C3 (empfohlen, Build-Umgebung `esp32c3`) oder klassischer ESP32 (Board `esp32dev`, Umgebung `esp32`)
  - Hinweis: Ein klassischer ESP32-D0WD-V3 hat die BattAir-Plugs in Tests überhaupt nicht empfangen, andere Bluetooth-Geräte aber schon. Mit derselben Firmware findet ein ESP32-C3 die Plugs zuverlässig. Ein älterer ESP32-D0WD Rev. 1.0 funktioniert ebenfalls.
- [PlatformIO](https://platformio.org/) (z. B. als VS-Code-Erweiterung)
- Bibliotheken werden automatisch geladen:
  - `NimBLE-Arduino` 1.4.x (2.x wird nicht unterstützt)
  - `home-assistant-integration` 2.1.x

## Installation

1. `include/config.example.h` nach `include/config.h` kopieren (falls noch nicht vorhanden).
2. WLAN und MQTT einstellen, wahlweise:
   - **in `config.h`**: `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_BROKER`, `MQTT_USERNAME`, `MQTT_PASSWORD` (für einen Broker ohne Login die Zugangsdaten leer lassen: `""`), oder
   - **im Browser**: ohne Änderung flashen, mit dem WLAN `BattAirMonitor-Setup` verbinden (Passwort `battair123`), `http://192.168.4.1/` öffnen und unter „Einstellungen“ eintragen.
3. Flashen: `pio run -e esp32c3 -t upload` (bzw. `-e esp32` für den klassischen ESP32), serielle Ausgabe: `pio device monitor`
4. Den ESP32 neben die Akkus legen. Nach der ersten Abfrage erscheint in Home Assistant das Gerät „BattAirMonitor“ mit allen Akkus.

## Einstellungen im Webinterface

Über den Knopf **Einstellungen** lassen sich WLAN (SSID, Passwort, Hostname) und MQTT (an/aus, Broker, Port, Benutzer, Passwort) ändern.

- Die Werte werden im Flash (NVS) gespeichert und haben Vorrang vor `config.h`. Nach dem Speichern startet der ESP neu.
- Passwörter werden nie an den Browser zurückgegeben. Ein leeres Passwortfeld lässt das gespeicherte Passwort unverändert. Zum Löschen gibt es „Passwort entfernen“.
- **Auf Standard zurücksetzen** löscht die gespeicherten Werte, danach gilt wieder `config.h`.
- Verbindet sich der ESP mit den neuen Daten nicht, öffnet er nach `WIFI_CONNECT_TIMEOUT_S` (30 s) wieder den Einrichtungs-Zugang. Das passiert auch, wenn das WLAN später ausfällt. Sobald das WLAN wieder verbunden ist und niemand mehr am Zugang angemeldet ist, schaltet er sich ab.
- Wer das Webinterface im Netz erreicht, kann die Einstellungen ändern. Wenn das stört: `WEB_USER` / `WEB_PASSWORD` in `config.h` setzen. Außerdem das Passwort `AP_PASSWORD` des Einrichtungs-Zugangs ändern.

## Einstellungen (Auszug aus `config.h`)

| Einstellung | Standard | Bedeutung |
|---|---|---|
| `DEEP_SLEEP_ENABLED` | `false` | `true` = Original-Verhalten mit Deep Sleep. Die Webseite ist dann nur kurz nach dem Aufwachen erreichbar. |
| `AUTO_SCAN_INTERVAL_MIN` | `60` | Automatische Abfrage im Dauerbetrieb, `0` = nur per Knopf |
| `SCAN_ON_BOOT` | `true` | Abfrage direkt nach dem Start |
| `HA_MAX_BATTERIES` | `25` | Anzahl der Akkus in HA (ArduinoHA erlaubt max. 255 Entitäten) |
| `HA_PUBLISH_TYPE` / `HA_PUBLISH_CYCLES` | `true` | Typ- und Zyklen-Sensoren anlegen |
| `HA_VOLTAGE_UNIT` | `"V"` | Einheit der Spannungssensoren (Werte sind mV, siehe unten) |
| `WEB_USER` / `WEB_PASSWORD` | leer | optionaler Login für die Webseite |
| `AP_FALLBACK_ENABLED` | `true` | Einrichtungs-Zugang öffnen, wenn das WLAN nicht erreichbar ist |
| `AP_SSID` / `AP_PASSWORD` | `BattAirMonitor-Setup` / `battair123` | Name und Passwort des Einrichtungs-Zugangs |
| `BLE_SCAN_DURATION_S` | `60` | Dauer der Suche nach Plugs |
| `BLE_CONNECT_ATTEMPTS` | `3` | Verbindungsversuche pro Akku |
| `MQTT_ENABLED` / `WEB_ENABLED` | `true` | MQTT bzw. Webserver abschalten |

WLAN- und MQTT-Werte in `config.h` sind Standardwerte. Wurden im Webinterface Einstellungen gespeichert, gelten diese.

## Home Assistant

Unverändert gegenüber dem Original:

- **Option**: `BatteryType` / `None` / `Range Test` / `Info`. Bei `Range Test` wird nur gesucht und der Type-Sensor zeigt den RSSI. Bei `Info` zeigt er „RSSI|Versuche“.
- **Clear Print Order** (`resetOrder`): `Reset` löscht die gespeicherte Reihenfolge. Danach wieder auf `Keep` stellen. Der Wert ist retained: Steht er auf `Reset`, wird die Reihenfolge bei jeder neuen MQTT-Verbindung erneut gelöscht.
- **Sleep Duration**: Anzahl der Schlafzyklen (nur im Deep-Sleep-Betrieb)
- **Found Devices**: Anzahl der zuletzt gefundenen Plugs
- **Wake up Counter**: zählt jede Abfrage (1 … 1000)
- Pro Akku: Name, Type, Cycles, Voltage, Cell Voltage 1–6

Hinweis: Das Original sendet die Spannungen als Millivolt, beschriftet sie aber mit „V“. Das ist so geblieben, damit vorhandene Statistiken weiterlaufen. Mit `HA_VOLTAGE_UNIT "mV"` stimmt die Einheit.

## Web-API

| Methode | Pfad | |
|---|---|---|
| GET | `/api/status` | Status und alle Akkudaten als JSON |
| POST | `/api/scan?mode=full` | neue Abfrage (`mode=range` = nur Signal prüfen) |
| POST | `/api/reset-order` | gespeicherte Reihenfolge löschen |
| GET | `/api/settings` | WLAN-/MQTT-Einstellungen (ohne Passwörter) |
| POST | `/api/settings` | Einstellungen speichern (Formularfelder), danach Neustart |
| POST | `/api/settings/reset` | zurück auf `config.h`, Neustart |
| POST | `/api/restart` | Neustart |
| GET | `/api/wifi-scan` | WLAN-Suche (`?start=1` startet sie, dann abfragen bis `running:false`) |

## Projektaufbau

```
include/config.h          Einstellungen (nicht im Git)
include/config.example.h  Vorlage
src/main.cpp              Start, Betriebsart, Deep Sleep
src/Settings.*            WLAN-/MQTT-Einstellungen im NVS (Standard aus config.h)
src/NetManager.*          WLAN, Einrichtungs-Zugang mit Captive Portal, mDNS
src/BatteryScanner.*      BLE-Suche und Auslesen (eigener Task), Akku-Reihenfolge
src/BattAirClass.*        Protokoll: Antworten entschlüsseln und auswerten
src/HaBridge.*            MQTT / Home Assistant
src/WebUi.*, web_index.h  Webserver, JSON-API und Webseite
tools/webtest/            Test der Webseite (Node.js): npm install && npm test
```

## FAQ

- **Ein Akku zeigt den richtigen Namen, aber alle Werte sind 0 bzw. „NotFound“**: Der Akku wurde gefunden, ließ sich aber nicht auslesen. Meist ist die Entfernung zu groß, oder das BattAir-Modul hat keine Spannung mehr. Auf der Webseite steht dann „Auslesen fehlgeschlagen“ mit den Werten der letzten erfolgreichen Abfrage.
- **Mehr als 25 Akkus?** Die Webseite zeigt bis zu `BLE_MAX_DEVICES` (30). An HA gehen höchstens `HA_MAX_BATTERIES`; mit `HA_PUBLISH_TYPE` und `HA_PUBLISH_CYCLES` auf `false` sind bis zu 31 möglich (dann auch `BLE_MAX_DEVICES` erhöhen).
- **Falsches WLAN-Passwort eingegeben, Gerät nicht mehr erreichbar?** Etwa 30 s warten, dann mit dem WLAN `BattAirMonitor-Setup` verbinden und `http://192.168.4.1/` öffnen.
- **Wird die gespeicherte Reihenfolge beim Flashen gelöscht?** Nein, sie liegt im NVS. Zum Löschen dient der Knopf auf der Webseite oder „Clear Print Order“ in HA.

## Lizenz

GNU Affero General Public License v3.0 (AGPL-3.0), siehe [LICENSE](LICENSE).

Das Projekt baut auf [christoph292/BattAirMonitorToHomeAssistant](https://github.com/christoph292/BattAirMonitorToHomeAssistant) auf, das unter der AGPL-3.0 steht, und bleibt deshalb unter derselben Lizenz. Wer eine veränderte Fassung weitergibt, muss den Quelltext ebenfalls unter der AGPL-3.0 bereitstellen.

Verwendete Bibliotheken: [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) (Apache-2.0) und [home-assistant-integration](https://github.com/dawidchyrzynski/arduino-home-assistant) (AGPL-3.0).
