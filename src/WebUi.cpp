#include "WebUi.h"
#include "AppState.h"
#include "BatteryScanner.h"
#include "HaBridge.h"
#include "NetManager.h"
#include "Settings.h"
#include "web_index.h"

#if WEB_ENABLED

#include <WebServer.h>
#include <WiFi.h>

namespace {

WebServer g_server(WEB_PORT);
uint32_t g_restartAtMs = 0;  // != 0: Neustart geplant

// Kleiner JSON-Schreiber, damit keine zusätzliche Bibliothek nötig ist
class Json {
 public:
  explicit Json(String& out) : _o(out) {}

  void beginObj(const char* key = nullptr) { k(key); _o += '{'; _first = true; }
  void endObj() { _o += '}'; _first = false; }
  void beginArr(const char* key = nullptr) { k(key); _o += '['; _first = true; }
  void endArr() { _o += ']'; _first = false; }

  void num(const char* key, int64_t v) { k(key); _o += String((long long)v); }
  void boolean(const char* key, bool v) { k(key); _o += v ? "true" : "false"; }
  void null(const char* key) { k(key); _o += "null"; }
  void str(const char* key, const String& v) {
    k(key);
    _o += '"';
    for (size_t i = 0; i < v.length(); i++) {
      char c = v[i];
      switch (c) {
        case '"':  _o += "\\\""; break;
        case '\\': _o += "\\\\"; break;
        case '\n': _o += "\\n"; break;
        case '\r': _o += "\\r"; break;
        case '\t': _o += "\\t"; break;
        default:
          if ((uint8_t)c < 0x20) {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\u%04x", c);
            _o += buf;
          } else {
            _o += c;
          }
      }
    }
    _o += '"';
  }

 private:
  void k(const char* key) {
    if (!_first) _o += ',';
    _first = false;
    if (key) {
      _o += '"';
      _o += key;
      _o += "\":";
    }
  }
  String& _o;
  bool _first = true;
};

const char* stateName(ScanState s) {
  switch (s) {
    case ScanState::Scanning: return "scanning";
    case ScanState::Reading:  return "reading";
    default:                  return "idle";
  }
}

const char* modeName(ScanMode m) { return m == ScanMode::Full ? "full" : "range"; }

void writeBattery(Json& j, int slot, const BatteryRecord& r, const ScanStatus& st, uint32_t now) {
  const BattAirClass& d = r.data;
  j.beginObj();
  j.num("slot", slot);
  j.str("label", slotLabel(slot));
  j.str("name", r.name);
  j.str("address", r.address);
  j.boolean("seen", r.seen);
  j.boolean("readOk", r.readOk);
  j.boolean("hasData", r.hasData);
  j.boolean("reading", st.state == ScanState::Reading && st.currentSlot == slot);
  j.boolean("ha", slot < HA_MAX_BATTERIES);
  j.num("rssi", r.rssi);
  j.num("attempts", r.attempts);
  if (r.hasData) {
    j.num("age", now - r.lastReadUptimeS);
    j.num("epoch", r.lastReadEpoch);
  } else {
    j.null("age");
    j.null("epoch");
  }

  if (r.hasData) {
    const auto& hw = d.HardwareInfoClass;
    const auto& rt0 = d.RealTimeParameter0Response;
    const auto& rt1 = d.RealTimeParameter1Response;
    const auto& ab = d.AbnormalStatisticsResponse;
    const auto& up = d.UserParameterResponse;
    const auto& oem = d.BatteryOEMParametersResponse;
    const auto& lr = d.LoopRecordResponse;

    j.str("type", hw.batteryTypeString);
    j.num("cells", hw.cells);
    j.beginArr("cellsMv");
    const int32_t cv[6] = { rt0.cellVoltage1, rt0.cellVoltage2, rt0.cellVoltage3,
                            rt0.cellVoltage4, rt0.cellVoltage5, rt0.cellVoltage6 };
    for (int c = 0; c < hw.cells && c < 6; c++) j.num(nullptr, cv[c]);
    j.endArr();
    j.num("temp", (int8_t)rt1.temperature);
    j.num("cycles", ab.batteryCycles);
    j.str("bleName", d.BleNameResponse.bleName);

    j.beginObj("hw");
    j.str("hwVersion", String(hw.mainHardwareVersion) + "." + String(hw.subHardwareVersion));
    j.str("swVersion", String(hw.mainSoftwareVersion) + "." + String(hw.subSoftwareVersion));
    j.num("versionFlag", hw.versionFlag);
    j.num("appId", hw.appID);
    j.num("bleId", hw.bleID);
    j.num("oemCustomer", hw.oEMCustomerNumber);
    j.num("productionDate", (uint32_t)hw.productionDate);
    j.boolean("balance", hw.balanceFunction);
    j.boolean("battTemp", hw.batteryTemperature);
    j.boolean("ambientTemp", hw.ambientTemperature);
    j.boolean("cellVoltage", hw.cellVoltage);
    j.boolean("overcharge", hw.overchargeProtection);
    j.boolean("overdischarge", hw.overDischargeProtection);
    j.endObj();

    j.beginObj("rt");
    j.num("charge", rt1.chargingCurrent);
    j.num("discharge", rt1.dischargingCurrent);
    j.num("electricity", rt1.electricity);
    j.endObj();

    j.beginObj("stats");
    j.num("cycles", ab.batteryCycles);
    j.num("errorLog", ab.errorLogRecord);
    j.num("outages", ab.outagesRecord);
    j.num("abnormalTemp", ab.abnormalTemperatureRecord);
    j.num("overpressure", ab.overpressureRecord);
    j.num("overdischarge", ab.overDischargeRecord);
    j.num("loopRecord", lr.recordNumber);
    j.num("loopCycle", lr.cycleNumber);
    j.endObj();

    j.beginObj("user");
    j.num("storageMv", up.userStorageVoltage);
    j.num("fullChargeMv", up.userFullChargeCutOffVoltage);
    j.num("recharge", up.userRechargingCurrent);
    j.num("selfDischargeTiming", up.userSelfDischargeTiming);
    j.num("led", up.lEDEnable);
    j.endObj();

    j.beginObj("oem");
    j.num("overDischargeMv", oem.singleCoreOverDischargeVoltage);
    j.num("dischargeMv", oem.singleCoreDischargeVoltage);
    j.num("fullChargeMv", oem.singleCoreFullChargingVoltage);
    j.num("storageMv", oem.singleCoreStorageVoltage);
    j.num("chargeRate", oem.chargingRate);
    j.num("dischargeRate", oem.dischargingRate);
    j.num("useTempLow", (int8_t)oem.useLowTemperatureLimit);
    j.num("useTempHigh", oem.useHighTemperatureLimit);
    j.num("storeTempLow", (int8_t)oem.storageLowTemperatureLimit);
    j.num("storeTempHigh", oem.storageHighTemperatureLimit);
    j.num("selfDischarge", oem.selfDischargeEnable);
    j.endObj();
  }
  j.endObj();
}

bool checkAuth() {
  if (strlen(WEB_USER) == 0) return true;
  if (g_server.authenticate(WEB_USER, WEB_PASSWORD)) return true;
  g_server.requestAuthentication();
  return false;
}

void handleIndex() {
  if (!checkAuth()) return;
  g_server.sendHeader("Cache-Control", "no-cache");
  g_server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleStatus() {
  if (!checkAuth()) return;
  const uint32_t now = uptimeS();
  const ScanStatus st = Scanner::status();

  String out;
  out.reserve(4096 + Scanner::slotCount() * 900);
  Json j(out);
  j.beginObj();
  j.str("fw", FW_VERSION);
  j.str("host", Settings::get().hostname);
  j.num("uptime", now);
  j.num("now", epochNow());

  j.beginObj("scan");
  j.str("state", stateName(st.state));
  j.boolean("busy", Scanner::busy());
  j.str("mode", modeName(st.mode));
  j.num("phaseElapsed", (millis() - st.phaseStartMs) / 1000);
  j.num("scanDuration", st.mode == ScanMode::Full ? BLE_SCAN_DURATION_S : BLE_SCAN_DURATION_RANGETEST_S);
  j.num("progress", st.progress);
  j.num("total", st.total);
  j.num("currentSlot", st.currentSlot);
  j.num("count", st.completedScans);
  if (st.completedScans > 0) {
    j.num("lastAge", now - st.lastScanEndUptimeS);
    j.num("lastEpoch", st.lastScanEndEpoch);
    j.str("lastMode", modeName(st.lastMode));
  } else {
    j.null("lastAge");
    j.null("lastEpoch");
    j.null("lastMode");
  }
  j.num("lastFound", st.lastFound);
  j.num("nextAuto", appNextAutoScanInS());
  j.endObj();

  j.beginObj("sys");
  j.boolean("deepSleep", DEEP_SLEEP_ENABLED);
  j.num("autoInterval", AUTO_SCAN_INTERVAL_MIN);
  j.num("option", g_optionMode);
  j.boolean("mqttEnabled", Ha::enabled());
  j.boolean("mqttConnected", Ha::connected());
  j.num("haMax", HA_MAX_BATTERIES);
  j.boolean("wifiConnected", Net::connected());
  j.str("ssid", Settings::get().wifiSsid);
  j.num("wifiRssi", Net::connected() ? WiFi.RSSI() : 0);
  j.str("ip", Net::connected() ? WiFi.localIP().toString() : String());
  j.boolean("apActive", Net::apActive());
  j.boolean("wifiOffDuringScan", BLE_WIFI_OFF_DURING_SCAN && !Net::apActive());
  j.str("apSsid", AP_SSID);
  j.str("apIp", Net::apIp());
  j.boolean("restarting", g_restartAtMs != 0);
  j.num("heap", ESP.getFreeHeap());
  j.endObj();

  j.beginArr("batteries");
  Scanner::lock();
  for (int i = 0; i < Scanner::slotCount(); i++) {
    const BatteryRecord& r = Scanner::record(i);
    if (!r.used) continue;
    writeBattery(j, i, r, st, now);
  }
  Scanner::unlock();
  j.endArr();
  j.endObj();

  g_server.sendHeader("Cache-Control", "no-cache");
  g_server.send(200, "application/json", out);
}

void handleScan() {
  if (!checkAuth()) return;
  ScanMode mode = g_server.arg("mode") == "range" ? ScanMode::RangeTest : ScanMode::Full;
  if (Scanner::requestScan(mode)) {
    g_server.send(202, "application/json", "{\"ok\":true}");
  } else {
    g_server.send(409, "application/json", "{\"ok\":false,\"error\":\"Es läuft bereits eine Abfrage\"}");
  }
}

// ------------------------------------------------------------ Einstellungen

void scheduleRestart() { g_restartAtMs = millis() + 1500; }

void handleGetSettings() {
  if (!checkAuth()) return;
  const AppSettings& c = Settings::get();
  String out;
  Json j(out);
  j.beginObj();
  j.boolean("stored", Settings::stored());
  j.str("wifiSsid", c.wifiSsid);
  j.boolean("wifiPasswordSet", c.wifiPassword.length() > 0);  // Passwörter werden nie ausgeliefert
  j.str("hostname", c.hostname);
  j.boolean("mqttEnabled", c.mqttEnabled);
  j.str("mqttBroker", c.mqttBroker);
  j.num("mqttPort", c.mqttPort);
  j.str("mqttUser", c.mqttUser);
  j.boolean("mqttPasswordSet", c.mqttPassword.length() > 0);
  j.endObj();
  g_server.sendHeader("Cache-Control", "no-cache");
  g_server.send(200, "application/json", out);
}

void sendError(int code, const String& msg) {
  String out;
  Json j(out);
  j.beginObj();
  j.boolean("ok", false);
  j.str("error", msg);
  j.endObj();
  g_server.send(code, "application/json", out);
}

// Formularfelder (application/x-www-form-urlencoded). Ein leeres Passwortfeld
// behält das bisherige Passwort, außer *PasswordClear=1 ist gesetzt.
void handlePostSettings() {
  if (!checkAuth()) return;
  AppSettings s = Settings::get();
  auto has = [](const char* k) { return g_server.hasArg(k); };
  auto arg = [](const char* k) { String v = g_server.arg(k); v.trim(); return v; };

  if (has("wifiSsid")) s.wifiSsid = arg("wifiSsid");
  if (has("hostname")) s.hostname = arg("hostname");
  if (g_server.arg("wifiPassword").length() > 0) {
    s.wifiPassword = g_server.arg("wifiPassword");  // Passwörter nicht trimmen
  } else if (g_server.arg("wifiPasswordClear") == "1") {
    s.wifiPassword = "";
  }

  if (has("mqttEnabled")) s.mqttEnabled = g_server.arg("mqttEnabled") == "1";
  if (has("mqttBroker")) s.mqttBroker = arg("mqttBroker");
  if (has("mqttPort")) {
    long port = arg("mqttPort").toInt();
    s.mqttPort = (port >= 1 && port <= 65535) ? (uint16_t)port : 0;
  }
  if (has("mqttUser")) s.mqttUser = arg("mqttUser");
  if (g_server.arg("mqttPassword").length() > 0) {
    s.mqttPassword = g_server.arg("mqttPassword");
  } else if (g_server.arg("mqttPasswordClear") == "1") {
    s.mqttPassword = "";
  }

  String err = Settings::validate(s);
  if (err.length()) return sendError(400, err);
  if (Scanner::busy()) return sendError(409, "Es läuft gerade eine Abfrage. Bitte warten, bis sie fertig ist.");
  if (!Settings::save(s)) return sendError(500, "Speichern im Flash fehlgeschlagen.");

  Serial.println("[Web] Einstellungen gespeichert, Neustart");
  g_server.send(200, "application/json", "{\"ok\":true,\"restart\":true}");
  scheduleRestart();
}

void handleResetSettings() {
  if (!checkAuth()) return;
  if (Scanner::busy()) return sendError(409, "Es läuft gerade eine Abfrage. Bitte warten, bis sie fertig ist.");
  Settings::resetToDefaults();
  Serial.println("[Web] Einstellungen auf Standard zurückgesetzt, Neustart");
  g_server.send(200, "application/json", "{\"ok\":true,\"restart\":true}");
  scheduleRestart();
}

void handleRestart() {
  if (!checkAuth()) return;
  g_server.send(200, "application/json", "{\"ok\":true,\"restart\":true}");
  scheduleRestart();
}

// WLAN-Suche läuft asynchron: ?start=1 startet sie, danach wird gepollt
void handleWifiScan() {
  if (!checkAuth()) return;
  int n = WiFi.scanComplete();
  if (g_server.arg("start") == "1" && n != WIFI_SCAN_RUNNING) {
    WiFi.scanDelete();
    WiFi.scanNetworks(true);
    n = WIFI_SCAN_RUNNING;
  }
  String out;
  Json j(out);
  j.beginObj();
  j.boolean("running", n == WIFI_SCAN_RUNNING);
  j.beginArr("networks");
  if (n > 0) {
    // doppelte SSIDs (mehrere Access Points) nur mit dem stärksten Signal
    for (int i = 0; i < n; i++) {
      String ssid = WiFi.SSID(i);
      if (ssid.length() == 0) continue;
      bool dup = false;
      for (int k = 0; k < n; k++) {
        if (k != i && WiFi.SSID(k) == ssid && (WiFi.RSSI(k) > WiFi.RSSI(i) || (WiFi.RSSI(k) == WiFi.RSSI(i) && k < i))) {
          dup = true;
          break;
        }
      }
      if (dup) continue;
      j.beginObj();
      j.str("ssid", ssid);
      j.num("rssi", WiFi.RSSI(i));
      j.boolean("open", WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
      j.endObj();
    }
  }
  j.endArr();
  j.endObj();
  g_server.send(200, "application/json", out);
}

// Captive Portal: Im AP-Modus alle unbekannten Adressen auf die Startseite umleiten
void handleNotFound() {
  if (Net::apActive()) {
    g_server.sendHeader("Location", "http://" + Net::apIp() + "/", true);
    g_server.send(302, "text/plain", "");
    return;
  }
  g_server.send(404, "text/plain", "Nicht gefunden");
}

void handleResetOrder() {
  if (!checkAuth()) return;
  Scanner::requestOrderReset();
  g_server.send(200, "application/json", "{\"ok\":true}");
}

}  // namespace

namespace WebUi {

void begin() {
  g_server.on("/", HTTP_GET, handleIndex);
  g_server.on("/api/status", HTTP_GET, handleStatus);
  g_server.on("/api/scan", HTTP_POST, handleScan);
  g_server.on("/api/reset-order", HTTP_POST, handleResetOrder);
  g_server.on("/api/settings", HTTP_GET, handleGetSettings);
  g_server.on("/api/settings", HTTP_POST, handlePostSettings);
  g_server.on("/api/settings/reset", HTTP_POST, handleResetSettings);
  g_server.on("/api/restart", HTTP_POST, handleRestart);
  g_server.on("/api/wifi-scan", HTTP_GET, handleWifiScan);
  g_server.onNotFound(handleNotFound);
  g_server.begin();
  Serial.printf("[Web] Webserver auf Port %d\n", WEB_PORT);
}

void loop() {
  g_server.handleClient();
  if (g_restartAtMs != 0 && (int32_t)(millis() - g_restartAtMs) >= 0) {
    Serial.println("Neustart …");
    Serial.flush();
    ESP.restart();
  }
}

}  // namespace WebUi

#else

namespace WebUi {
void begin() {}
void loop() {}
}  // namespace WebUi

#endif
