#include "BatteryScanner.h"

#include <NimBLEDevice.h>
#include <Preferences.h>
#include <vector>

namespace {

// Preferences-Namespace und Schlüssel wie im Original, damit eine bereits
// gespeicherte Reihenfolge nach dem Update erhalten bleibt.
constexpr const char* PREF_NS = "my-app";

// Anfragen an den Adapter (werden mit dem letzten MAC-Byte XOR-verschlüsselt).
// Antwort-Code = Anfrage + 1, siehe BattAirClass::setDataToEncrypt.
const uint8_t REQUESTS[][4] = {
  { 0x02, 0x00, 0x00, 0x00 },  // Hardware-Info (Typ, Zellenzahl) – muss vor 0x10 kommen
  { 0x04, 0x00, 0x00, 0x00 },  // Statistik (Zyklen, Fehler)
  { 0x0E, 0x00, 0x00, 0x00 },  // Benutzer-Parameter
  { 0x10, 0x00, 0x00, 0x00 },  // Echtzeit 0 (Zellspannungen)
  { 0x12, 0x00, 0x00, 0x00 },  // Echtzeit 1 (Temperatur, Ströme)
  { 0x14, 0x00, 0x00, 0x00 },  // OEM-Parameter
  { 0x16, 0x00, 0x00, 0x00 },
  { 0x26, 0x00, 0x00, 0x00 },
  { 0x28, 0x00, 0x00, 0x00 },
  { 0x06, 0x00, 0x00, 0x00 },  // BLE-Name
  { 0x04, 0x00, 0x00, 0x00 },
  { 0x0A, 0x00, 0x00, 0x00 },  // Zyklus-Aufzeichnung
  { 0x02, 0x00, 0x00, 0x00 },
};

constexpr uint32_t JOB_SCAN_FULL  = 1 << 0;
constexpr uint32_t JOB_SCAN_RANGE = 1 << 1;
constexpr uint32_t JOB_RESET      = 1 << 2;

struct FoundDevice {
  NimBLEAddress address;
  String name;
  int rssi;
};

SemaphoreHandle_t g_mutex;       // schützt g_records und g_status
SemaphoreHandle_t g_foundMutex;  // schützt g_found (Scan-Callback vs. Worker)

// Abstimmung mit dem WLAN: Der Worker bittet den loop-Task, das WLAN ab- bzw.
// wieder einzuschalten, und wartet auf die Bestätigung. WLAN-Funktionen werden
// so nur im loop-Task aufgerufen, wo auch Webserver und MQTT laufen.
enum RadioReq : uint8_t { RADIO_NONE, RADIO_WANT_OFF, RADIO_WANT_ON };
volatile uint8_t g_radioReq = RADIO_NONE;
volatile uint32_t g_radioReqMs = 0;
SemaphoreHandle_t g_radioDone;
TaskHandle_t g_task = nullptr;
volatile bool g_busy = false;

BatteryRecord g_records[BLE_MAX_DEVICES];
ScanStatus g_status;
std::vector<String> g_order;     // gespeicherte Reihenfolge der Akku-Namen
std::vector<FoundDevice> g_found;
BattAirClass g_work;             // Ziel der Notifications während des Auslesens
volatile uint32_t g_advTotal = 0;  // Diagnose: alle empfangenen Werbepakete der Suche
volatile uint32_t g_advNamed = 0;  // davon mit Namen

// ------------------------------------------------------------------ Reihenfolge

void saveOrder() {
  Preferences prefs;
  if (!prefs.begin(PREF_NS, false)) {
    Serial.println("[Scan] NVS nicht verfügbar");
    return;
  }
  prefs.putUInt("vector_size", g_order.size());
  for (size_t i = 0; i < g_order.size(); i++) {
    prefs.putString(("device_" + String(i)).c_str(), g_order[i]);
  }
  prefs.end();
}

void loadOrder() {
  g_order.clear();
  Preferences prefs;
  if (!prefs.begin(PREF_NS, false)) {
    Serial.println("[Scan] NVS nicht verfügbar");
    return;
  }
  size_t n = prefs.getUInt("vector_size", 0);
  for (size_t i = 0; i < n; i++) {
    String name = prefs.getString(("device_" + String(i)).c_str(), "default");
    Serial.printf("[Scan] Reihenfolge %u: %s\n", (unsigned)i, name.c_str());
    g_order.push_back(name);
  }
  prefs.end();
}

int orderIndex(const String& name) {
  for (size_t i = 0; i < g_order.size(); i++) {
    if (g_order[i] == name) return (int)i;
  }
  return -1;
}

void doOrderReset() {
  Serial.println("[Scan] Reihenfolge wird zurückgesetzt");
  Preferences prefs;
  if (prefs.begin(PREF_NS, false)) {
    prefs.clear();
    prefs.end();
  }
  g_order.clear();
  xSemaphoreTakeRecursive(g_mutex, portMAX_DELAY);
  for (auto& r : g_records) r = BatteryRecord();
  xSemaphoreGiveRecursive(g_mutex);
}

// ------------------------------------------------------------------ BLE

// Gerätenamen wie im Original kürzen: "BATAIR" abschneiden, erstes "0000" entfernen.
// Muss gleich bleiben, sonst passt die gespeicherte Reihenfolge nicht mehr.
String cleanName(const std::string& raw) {
  String name = String(raw.c_str()).substring(6);
  int idx = name.indexOf("0000");
  if (idx >= 0) name.remove(idx, 4);
  return name;
}

class AdvCallbacks : public NimBLEAdvertisedDeviceCallbacks {
  void onResult(NimBLEAdvertisedDevice* dev) override {
    g_advTotal++;
    if (dev->haveName()) g_advNamed++;
#if BLE_LOG_ALL_DEVICES
    {
      String mfr;
      if (dev->haveManufacturerData()) {
        std::string m = dev->getManufacturerData();
        char hx[4];
        for (size_t i = 0; i < m.size() && i < 24; i++) {
          snprintf(hx, sizeof(hx), "%02X", (uint8_t)m[i]);
          mfr += hx;
        }
      }
      Serial.printf("[Scan] %6lus Gerät %s  RSSI %4d  Name \"%s\"  Hersteller %s  %s\n", millis() / 1000, dev->getAddress().toString().c_str(),
                    dev->getRSSI(), dev->haveName() ? dev->getName().c_str() : "", mfr.c_str(),
                    dev->isConnectable() ? "verbindbar" : "");
    }
#endif
    if (!dev->haveName()) return;
    std::string raw = dev->getName();
    // Groß-/Kleinschreibung egal: Plugs melden sich als "BATAIR…" oder "BatAir…"
    std::string upper = raw;
    for (auto& ch : upper) ch = toupper((unsigned char)ch);
    if (upper.find(BLE_NAME_FILTER) == std::string::npos) return;

    xSemaphoreTake(g_foundMutex, portMAX_DELAY);
    bool known = false;
    for (const auto& f : g_found) {
      if (f.address == dev->getAddress()) { known = true; break; }
    }
    if (!known) {
      g_found.push_back({ dev->getAddress(), cleanName(raw), dev->getRSSI() });
    }
    xSemaphoreGive(g_foundMutex);

    if (!known) {
      Serial.printf("[Scan] gefunden: %s  %s  RSSI %d\n", raw.c_str(),
                    dev->getAddress().toString().c_str(), dev->getRSSI());
    }
  }
};
AdvCallbacks g_advCallbacks;

void onNotify(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool) {
  // Kopie in einen genullten Puffer: die Parser lesen feste Positionen und
  // dürfen auch bei kurzen Paketen nicht über das Ende hinauslesen.
  uint8_t buf[64] = { 0 };
  size_t n = length < sizeof(buf) ? length : sizeof(buf);
  memcpy(buf, data, n);
  g_work.setDataToEncrypt(buf, n);
}

// Liest einen verbundenen Adapter aus (Protokoll wie im Original)
bool readBattery(NimBLEClient* client, const NimBLEAddress& address) {
  unsigned int b[6];
  std::string mac = address.toString();
  if (sscanf(mac.c_str(), "%x:%x:%x:%x:%x:%x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6) {
    Serial.printf("[Scan] MAC nicht lesbar: %s\n", mac.c_str());
    return false;
  }
  const uint8_t key = (uint8_t)b[5];  // letztes MAC-Byte = XOR-Schlüssel
  g_work.setMacAdress(key);

  NimBLERemoteService* service = client->getService(BATTAIR_SERVICE_UUID);
  if (service == nullptr) {
    Serial.println("[Scan] Service nicht gefunden");
    return false;
  }
  NimBLERemoteCharacteristic* ch = service->getCharacteristic(BATTAIR_CHARACTERISTIC_UUID);
  if (ch == nullptr) {
    Serial.println("[Scan] Charakteristik nicht gefunden");
    return false;
  }

  if (ch->canRead()) ch->readValue();
  delay(200);

  // Anmeldung: MAC in umgekehrter Reihenfolge
  uint8_t login[11] = { 0x00, 0x00, 0x00,
                        (uint8_t)b[5], (uint8_t)b[4], (uint8_t)b[3],
                        (uint8_t)b[2], (uint8_t)b[1], (uint8_t)b[0],
                        0x01, (uint8_t)b[5] };
  for (auto& v : login) v ^= key;
  ch->writeValue(login, sizeof(login), false);
  delay(500);

  if (!ch->canNotify() || !ch->subscribe(true, onNotify)) {
    Serial.println("[Scan] Notify nicht möglich");
    return false;
  }
  delay(500);

  for (const auto& req : REQUESTS) {
    uint8_t enc[4];
    for (int j = 0; j < 4; j++) enc[j] = req[j] ^ key;
    ch->writeValue(enc, sizeof(enc), false);
    delay(BLE_REQUEST_DELAY_MS);
  }
  return true;
}

void setPhase(ScanState state, ScanMode mode) {
  xSemaphoreTakeRecursive(g_mutex, portMAX_DELAY);
  g_status.state = state;
  g_status.mode = mode;
  g_status.phaseStartMs = millis();
  xSemaphoreGiveRecursive(g_mutex);
}

void runScan(ScanMode mode) {
  const uint32_t duration = mode == ScanMode::Full ? BLE_SCAN_DURATION_S : BLE_SCAN_DURATION_RANGETEST_S;
  Serial.printf("[Scan] Suche startet (%s, %u s)\n", mode == ScanMode::Full ? "voll" : "Range-Test",
                (unsigned)duration);

  xSemaphoreTakeRecursive(g_mutex, portMAX_DELAY);
  g_status.currentSlot = -1;
  g_status.progress = 0;
  g_status.total = 0;
  xSemaphoreGiveRecursive(g_mutex);
  setPhase(ScanState::Scanning, mode);

  xSemaphoreTake(g_foundMutex, portMAX_DELAY);
  g_found.clear();
  xSemaphoreGive(g_foundMutex);
  g_advTotal = 0;
  g_advNamed = 0;

  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->start(duration, false);  // blockiert bis zum Ende der Suche
  scan->clearResults();

  xSemaphoreTake(g_foundMutex, portMAX_DELAY);
  std::vector<FoundDevice> found = g_found;
  xSemaphoreGive(g_foundMutex);
  Serial.printf("[Scan] %u BattAir-Plugs gefunden (%u BLE-Geräte empfangen, %u mit Namen)\n",
                (unsigned)found.size(), (unsigned)g_advTotal, (unsigned)g_advNamed);

  // Neue Akkus hinten an die Reihenfolge anhängen und speichern
  bool orderChanged = false;
  for (const auto& f : found) {
    if (orderIndex(f.name) < 0) {
      g_order.push_back(f.name);
      orderChanged = true;
    }
  }
  if (orderChanged) saveOrder();

  xSemaphoreTakeRecursive(g_mutex, portMAX_DELAY);
  for (int i = 0; i < BLE_MAX_DEVICES; i++) {
    BatteryRecord& r = g_records[i];
    r.used = i < (int)g_order.size();
    if (r.used) r.name = g_order[i];
    r.seen = false;
  }
  for (const auto& f : found) {
    int slot = orderIndex(f.name);
    if (slot < 0 || slot >= BLE_MAX_DEVICES) continue;
    g_records[slot].seen = true;
    g_records[slot].rssi = f.rssi;
    g_records[slot].address = f.address.toString().c_str();
  }
  for (auto& r : g_records) {
    if (!r.seen) r.readOk = false;
  }
  g_status.total = found.size();
  xSemaphoreGiveRecursive(g_mutex);

  if (mode == ScanMode::Full) {
    setPhase(ScanState::Reading, mode);
    for (size_t k = 0; k < found.size(); k++) {
      const FoundDevice& f = found[k];
      int slot = orderIndex(f.name);
      if (slot < 0 || slot >= BLE_MAX_DEVICES) {
        Serial.printf("[Scan] %s: kein freier Platz (max. %d)\n", f.name.c_str(), BLE_MAX_DEVICES);
        continue;
      }

      xSemaphoreTakeRecursive(g_mutex, portMAX_DELAY);
      g_status.currentSlot = slot;
      g_status.progress = k;
      xSemaphoreGiveRecursive(g_mutex);

      Serial.printf("[Scan] Lese %s (%s) auf Platz %s\n", f.name.c_str(),
                    f.address.toString().c_str(), slotLabel(slot).c_str());

      bool ok = false;
      int attempt = 0;
      while (attempt < BLE_CONNECT_ATTEMPTS && !ok) {
        attempt++;
        g_work.reset();
        NimBLEClient* client = NimBLEDevice::createClient();
        if (client == nullptr) {
          Serial.println("[Scan] kein BLE-Client verfügbar");
          break;
        }
        client->setConnectTimeout(BLE_CONNECT_TIMEOUT_S);
        if (client->connect(f.address)) {
          bool done = readBattery(client, f.address);
          client->disconnect();
          const uint16_t needed = BattAirClass::RX_HARDWARE | BattAirClass::RX_REALTIME0;
          ok = done && (g_work.receivedMask & needed) == needed;
          if (done && !ok) Serial.println("[Scan] Antworten unvollständig");
        } else {
          Serial.printf("[Scan] Verbindung fehlgeschlagen (Versuch %d)\n", attempt);
        }
        NimBLEDevice::deleteClient(client);
        if (!ok && attempt < BLE_CONNECT_ATTEMPTS) delay(BLE_RETRY_DELAY_MS);
      }

      xSemaphoreTakeRecursive(g_mutex, portMAX_DELAY);
      BatteryRecord& r = g_records[slot];
      r.attempts = attempt;
      r.readOk = ok;
      if (ok) {
        r.data = g_work;
        r.data.Name = f.name;
        r.data.Rssi = f.rssi;
        r.data.Status = String(f.rssi) + "|" + String(attempt);
        r.hasData = true;
        r.lastReadUptimeS = uptimeS();
        r.lastReadEpoch = epochNow();
      }
      xSemaphoreGiveRecursive(g_mutex);
      Serial.printf("[Scan] %s: %s nach %d Versuch(en)\n", f.name.c_str(), ok ? "OK" : "FEHLER", attempt);
    }
  }

  xSemaphoreTakeRecursive(g_mutex, portMAX_DELAY);
  g_status.state = ScanState::Idle;
  g_status.currentSlot = -1;
  g_status.completedScans++;
  g_status.lastScanEndUptimeS = uptimeS();
  g_status.lastScanEndEpoch = epochNow();
  g_status.lastFound = found.size();
  g_status.lastMode = mode;
  xSemaphoreGiveRecursive(g_mutex);
  Serial.println("[Scan] Abfrage beendet");
}

void radioHandshake(RadioReq req) {
#if BLE_WIFI_OFF_DURING_SCAN
  xSemaphoreTake(g_radioDone, 0);  // alte Bestätigung verwerfen
  g_radioReqMs = millis();
  g_radioReq = req;
  if (xSemaphoreTake(g_radioDone, pdMS_TO_TICKS(15000)) != pdTRUE) {
    Serial.println("[Scan] WLAN-Umschaltung nicht bestätigt, es geht trotzdem weiter");
  }
  g_radioReq = RADIO_NONE;
#else
  (void)req;
#endif
}

void workerTask(void*) {
  for (;;) {
    uint32_t jobs = 0;
    xTaskNotifyWait(0, UINT32_MAX, &jobs, portMAX_DELAY);
    if (jobs & JOB_RESET) doOrderReset();
    if (jobs & (JOB_SCAN_FULL | JOB_SCAN_RANGE)) {
      radioHandshake(RADIO_WANT_OFF);
      runScan(jobs & JOB_SCAN_FULL ? ScanMode::Full : ScanMode::RangeTest);
      radioHandshake(RADIO_WANT_ON);
    }
    g_busy = false;
  }
}

}  // namespace

namespace Scanner {

void begin() {
  g_mutex = xSemaphoreCreateRecursiveMutex();
  g_foundMutex = xSemaphoreCreateMutex();
  g_radioDone = xSemaphoreCreateBinary();

  loadOrder();
  for (int i = 0; i < BLE_MAX_DEVICES && i < (int)g_order.size(); i++) {
    g_records[i].used = true;
    g_records[i].name = g_order[i];
  }

  NimBLEDevice::init("");
  NimBLEDevice::setPower(BLE_TX_POWER);
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&g_advCallbacks, false);
  scan->setActiveScan(true);
  scan->setDuplicateFilter(true);
  scan->setInterval(BLE_SCAN_INTERVAL_MS);
  scan->setWindow(BLE_SCAN_WINDOW_MS);

  // ohne feste Kernbindung: läuft auch auf Einkern-Chips wie dem ESP32-C3
  xTaskCreatePinnedToCore(workerTask, "battair", 8192, nullptr, 1, &g_task, tskNO_AFFINITY);
}

bool requestScan(ScanMode mode) {
  // Alle Aufrufer laufen im Arduino-loop-Task, daher reicht das Flag
  if (g_busy || g_task == nullptr) return false;
  g_busy = true;
  xTaskNotify(g_task, mode == ScanMode::Full ? JOB_SCAN_FULL : JOB_SCAN_RANGE, eSetBits);
  return true;
}

bool busy() { return g_busy; }

bool radioOffRequested(uint32_t& sinceMs) {
  sinceMs = g_radioReqMs;
  return g_radioReq == RADIO_WANT_OFF;
}
bool radioOnRequested() { return g_radioReq == RADIO_WANT_ON; }
void radioDone() {
  g_radioReq = RADIO_NONE;
  xSemaphoreGive(g_radioDone);
}

void requestOrderReset() {
  if (g_task) xTaskNotify(g_task, JOB_RESET, eSetBits);
}

void lock() { xSemaphoreTakeRecursive(g_mutex, portMAX_DELAY); }
void unlock() { xSemaphoreGiveRecursive(g_mutex); }

const BatteryRecord& record(int slot) { return g_records[slot]; }

ScanStatus status() {
  lock();
  ScanStatus s = g_status;
  unlock();
  return s;
}

}  // namespace Scanner
