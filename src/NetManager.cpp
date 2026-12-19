#include "NetManager.h"
#include "AppState.h"
#include "Settings.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>

namespace {

DNSServer g_dns;
bool g_ap = false;
bool g_mdns = false;
bool g_timeConfigured = false;
uint32_t g_disconnectedSinceMs = 0;  // 0 = verbunden
uint32_t g_connectedSinceMs = 0;
uint32_t g_lastStaAttemptMs = 0;     // letzter Verbindungsversuch im AP-Modus
bool g_staAttemptRunning = false;
bool g_paused = false;               // WLAN für die Bluetooth-Abfrage aus

// Im AP-Modus darf der ESP nicht dauernd nach dem WLAN suchen: Jede Suche
// springt über alle Kanäle, der AP ist dann kaum erreichbar und Geräte
// scheitern an der Anmeldung. Deshalb nur alle AP_STA_RETRY_S einmal
// versuchen und nur, wenn niemand am AP angemeldet ist.
void staAttempt() {
  const AppSettings& cfg = Settings::get();
  if (cfg.wifiSsid.length() == 0) return;
  Serial.printf("[Net] Neuer Verbindungsversuch mit \"%s\"\n", cfg.wifiSsid.c_str());
  WiFi.begin(cfg.wifiSsid.c_str(), cfg.wifiPassword.c_str());
  g_lastStaAttemptMs = millis();
  g_staAttemptRunning = true;
}

void staStop() {
  WiFi.disconnect(false);  // nur die STA-Verbindung, der AP bleibt
  g_staAttemptRunning = false;
}

void startAp() {
#if AP_FALLBACK_ENABLED
  if (g_ap) return;
  Serial.printf("[Net] Starte Einrichtungs-AP \"%s\"\n", AP_SSID);
  WiFi.setAutoReconnect(false);  // keine Dauersuche, siehe staAttempt()
  staStop();
  WiFi.mode(WIFI_AP_STA);
  const char* pass = strlen(AP_PASSWORD) >= 8 ? AP_PASSWORD : nullptr;
  if (!WiFi.softAP(AP_SSID, pass)) {
    Serial.println("[Net] AP konnte nicht gestartet werden");
    return;
  }
  // Captive Portal: alle DNS-Anfragen auf den ESP umleiten
  g_dns.start(53, "*", WiFi.softAPIP());
  g_ap = true;
  g_lastStaAttemptMs = millis();
  Serial.printf("[Net] Webinterface: http://%s/\n", WiFi.softAPIP().toString().c_str());
#endif
}

void stopAp() {
  if (!g_ap) return;
  Serial.println("[Net] WLAN verbunden, Einrichtungs-AP wird beendet");
  g_dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  g_ap = false;
}

void onConnected() {
  Serial.printf("[Net] WLAN verbunden, IP %s\n", WiFi.localIP().toString().c_str());
  if (!g_timeConfigured) {
    configTzTime(TZ_INFO, NTP_SERVER);
    g_timeConfigured = true;
  }
  if (!g_mdns && MDNS.begin(Settings::get().hostname.c_str())) {
    MDNS.addService("http", "tcp", WEB_PORT);
    g_mdns = true;
    Serial.printf("[Net] Webseite: http://%s.local/\n", Settings::get().hostname.c_str());
  }
}

}  // namespace

namespace Net {

void begin() {
  const AppSettings& cfg = Settings::get();
  WiFi.persistent(false);  // Zugangsdaten verwalten wir selbst
  WiFi.setHostname(cfg.hostname.c_str());
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);

  if (cfg.wifiSsid.length() == 0) {
    Serial.println("[Net] Kein WLAN eingerichtet");
    g_disconnectedSinceMs = millis();
    startAp();
    return;
  }

  WiFi.begin(cfg.wifiSsid.c_str(), cfg.wifiPassword.c_str());
  Serial.printf("[Net] Verbinde mit \"%s\"", cfg.wifiSsid.c_str());
  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_CONNECT_TIMEOUT_S * 1000UL) {
    Serial.print('.');
    delay(250);
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    g_connectedSinceMs = millis();
    onConnected();
  } else {
    Serial.println("[Net] WLAN nicht erreichbar, es wird im Hintergrund weiter versucht");
    g_disconnectedSinceMs = millis();
    startAp();
  }
}

void loop() {
  if (g_paused) return;
  if (g_ap) g_dns.processNextRequest();

  const bool up = WiFi.status() == WL_CONNECTED;
  if (up) {
    g_staAttemptRunning = false;
    if (g_disconnectedSinceMs != 0) {
      g_disconnectedSinceMs = 0;
      g_connectedSinceMs = millis();
      onConnected();
    }
    // AP erst abschalten, wenn die Verbindung stabil ist und niemand mehr am AP hängt
    if (g_ap && millis() - g_connectedSinceMs > 30000UL && WiFi.softAPgetStationNum() == 0) stopAp();
  } else {
    if (g_disconnectedSinceMs == 0) {
      g_disconnectedSinceMs = millis();
      Serial.println("[Net] WLAN-Verbindung verloren");
    }
    if (!g_ap && millis() - g_disconnectedSinceMs > WIFI_CONNECT_TIMEOUT_S * 1000UL) startAp();

    if (g_ap) {
      const bool clients = WiFi.softAPgetStationNum() > 0;
      if (g_staAttemptRunning && (clients || millis() - g_lastStaAttemptMs > 15000UL)) {
        // Jemand nutzt den AP oder der Versuch dauert zu lange -> Suche beenden
        staStop();
      } else if (!g_staAttemptRunning && !clients && millis() - g_lastStaAttemptMs > AP_STA_RETRY_S * 1000UL) {
        staAttempt();
      }
    }
  }
}

bool pause() {
  if (g_ap || g_paused) return false;
  Serial.println("[Net] WLAN für die Bluetooth-Abfrage aus");
  if (g_mdns) {
    MDNS.end();
    g_mdns = false;
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  g_paused = true;
  return true;
}

void resume() {
  if (!g_paused) return;
  g_paused = false;
  const AppSettings& cfg = Settings::get();
  Serial.println("[Net] WLAN wieder an");
  WiFi.setHostname(cfg.hostname.c_str());
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(cfg.wifiSsid.c_str(), cfg.wifiPassword.c_str());
  g_disconnectedSinceMs = millis();  // nach WIFI_CONNECT_TIMEOUT_S ohne Verbindung -> AP
}

bool paused() { return g_paused; }

bool connected() { return WiFi.status() == WL_CONNECTED; }
bool apActive() { return g_ap; }
int apClients() { return g_ap ? WiFi.softAPgetStationNum() : 0; }
String apIp() { return g_ap ? WiFi.softAPIP().toString() : String(); }

}  // namespace Net
