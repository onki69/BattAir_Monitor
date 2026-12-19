#include "Settings.h"
#include "config.h"

#include <Preferences.h>

namespace {

constexpr const char* NS = "settings";
AppSettings g_settings;
bool g_stored = false;

AppSettings defaults() {
  AppSettings s;
  s.wifiSsid = WIFI_SSID;
  s.wifiPassword = WIFI_PASSWORD;
  s.hostname = WIFI_HOSTNAME;
  s.mqttEnabled = MQTT_ENABLED;
  s.mqttBroker = MQTT_BROKER;
  s.mqttPort = MQTT_PORT;
  s.mqttUser = MQTT_USERNAME;
  s.mqttPassword = MQTT_PASSWORD;
  return s;
}

}  // namespace

namespace Settings {

void load() {
  g_settings = defaults();
  g_stored = false;
  Preferences p;
  if (!p.begin(NS, true)) return;  // Namespace existiert noch nicht -> Standardwerte
  g_stored = p.getBool("stored", false);
  if (g_stored) {
    g_settings.wifiSsid = p.getString("ssid", g_settings.wifiSsid);
    g_settings.wifiPassword = p.getString("wpass", g_settings.wifiPassword);
    g_settings.hostname = p.getString("host", g_settings.hostname);
    g_settings.mqttEnabled = p.getBool("mqen", g_settings.mqttEnabled);
    g_settings.mqttBroker = p.getString("mqhost", g_settings.mqttBroker);
    g_settings.mqttPort = p.getUShort("mqport", g_settings.mqttPort);
    g_settings.mqttUser = p.getString("mquser", g_settings.mqttUser);
    g_settings.mqttPassword = p.getString("mqpass", g_settings.mqttPassword);
  }
  p.end();
  Serial.printf("[Settings] %s\n", g_stored ? "aus dem Webinterface geladen" : "Standardwerte aus config.h");
}

const AppSettings& get() { return g_settings; }

bool save(const AppSettings& s) {
  Preferences p;
  if (!p.begin(NS, false)) return false;
  bool ok = true;
  ok &= p.putString("ssid", s.wifiSsid) == s.wifiSsid.length();
  ok &= p.putString("wpass", s.wifiPassword) == s.wifiPassword.length();
  ok &= p.putString("host", s.hostname) == s.hostname.length();
  ok &= p.putBool("mqen", s.mqttEnabled) > 0;
  ok &= p.putString("mqhost", s.mqttBroker) == s.mqttBroker.length();
  ok &= p.putUShort("mqport", s.mqttPort) > 0;
  ok &= p.putString("mquser", s.mqttUser) == s.mqttUser.length();
  ok &= p.putString("mqpass", s.mqttPassword) == s.mqttPassword.length();
  if (ok) ok &= p.putBool("stored", true) > 0;
  p.end();
  return ok;
}

void resetToDefaults() {
  Preferences p;
  if (p.begin(NS, false)) {
    p.clear();
    p.end();
  }
}

bool stored() { return g_stored; }

String validate(const AppSettings& s) {
  if (s.wifiSsid.length() > 32) return "Die SSID darf höchstens 32 Zeichen lang sein.";
  if (s.wifiPassword.length() > 0 && (s.wifiPassword.length() < 8 || s.wifiPassword.length() > 63))
    return "Das WLAN-Passwort muss 8 bis 63 Zeichen lang sein (oder leer für ein offenes Netz).";
  if (s.hostname.length() == 0 || s.hostname.length() > 32) return "Der Hostname muss 1 bis 32 Zeichen lang sein.";
  for (size_t i = 0; i < s.hostname.length(); i++) {
    char c = s.hostname[i];
    bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
    if (!ok) return "Der Hostname darf nur Buchstaben, Ziffern und '-' enthalten.";
  }
  if (s.hostname[0] == '-' || s.hostname[s.hostname.length() - 1] == '-')
    return "Der Hostname darf nicht mit '-' beginnen oder enden.";
  if (s.mqttEnabled) {
    if (s.mqttBroker.length() == 0) return "Bitte die Adresse des MQTT-Brokers angeben.";
    if (s.mqttBroker.length() > 64) return "Die Broker-Adresse ist zu lang.";
    if (s.mqttPort == 0) return "Der MQTT-Port muss zwischen 1 und 65535 liegen.";
  }
  if (s.mqttUser.length() > 64 || s.mqttPassword.length() > 64) return "MQTT-Benutzer oder -Passwort ist zu lang.";
  return "";
}

}  // namespace Settings
