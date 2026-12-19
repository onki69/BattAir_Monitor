#include "HaBridge.h"
#include "AppState.h"
#include "BatteryScanner.h"
#include "Settings.h"

#include <ArduinoHA.h>
#include <WiFi.h>

namespace {

constexpr int ENTITIES_PER_BATTERY = 8 + (HA_PUBLISH_TYPE ? 1 : 0) + (HA_PUBLISH_CYCLES ? 1 : 0);
constexpr int GLOBAL_ENTITIES = 5;
constexpr int TOTAL_ENTITIES = GLOBAL_ENTITIES + HA_MAX_BATTERIES * ENTITIES_PER_BATTERY;

// HAMqtt nimmt höchstens maxDevicesTypesNb Entitäten an, der Parameter ist ein uint8_t
static_assert(TOTAL_ENTITIES <= 255,
              "Zu viele Home-Assistant-Entitäten: HA_MAX_BATTERIES in config.h verringern");
static_assert(HA_MAX_BATTERIES <= BLE_MAX_DEVICES, "HA_MAX_BATTERIES darf nicht größer als BLE_MAX_DEVICES sein");

WiFiClient g_client;
byte g_deviceId[] = HA_DEVICE_ID;
HADevice g_device(g_deviceId, sizeof(g_deviceId));
HAMqtt g_mqtt(g_client, g_device, TOTAL_ENTITIES);

// Allgemeine Entitäten (IDs wie im Original). Müssen nach g_mqtt stehen.
HANumber g_sleepTimeCounter("SleepTimeCounter");
HASelect g_option("Option");
HASelect g_resetOrder("resetOrder");
HASensorNumber g_foundDevices("foundDevices");
HASensorNumber g_wakeUpCounter("lapCounter");

struct BatteryEntities {
  HASensor* name = nullptr;
  HASensor* type = nullptr;
  HASensorNumber* cycles = nullptr;
  HASensorNumber* voltage = nullptr;
  HASensorNumber* cell[6] = { nullptr };
};
BatteryEntities g_bat[HA_MAX_BATTERIES];

bool g_publishPending = false;
uint32_t g_lastPublishMs = 0;
bool g_everPublished = false;

// ArduinoHA speichert nur Zeiger auf IDs und Namen, daher dauerhaft anlegen
const char* keep(const String& s) { return strdup(s.c_str()); }

void onOption(int8_t index, HASelect* sender) {
  if (index < 0 || index > 3) return;
  g_optionMode = index;
  sender->setState(index);
  Serial.printf("[HA] Option = %d\n", index);
}

void onResetOrder(int8_t index, HASelect* sender) {
  if (index < 0 || index > 1) return;
  if (index == 1) Scanner::requestOrderReset();
  sender->setState(index);
}

void onSleepCounter(HANumeric number, HANumber* sender) {
  if (number.isSet()) {
    g_maxSleepCount = number.toInt8();
    Serial.printf("[HA] Sleep Duration = %d\n", g_maxSleepCount);
  }
  sender->setState(number);
}

void onConnected() {
  // Nach (Wieder-)Verbindung die letzten Werte erneut senden
  if (g_everPublished) g_publishPending = true;
}

void publishAll() {
  ScanStatus st = Scanner::status();
  g_wakeUpCounter.setValue((int32_t)g_lapCounter, true);
  g_foundDevices.setValue((int32_t)st.lastFound, true);

  for (int i = 0; i < HA_MAX_BATTERIES; i++) {
    // Werte unter Sperre kopieren, senden ohne Sperre
    Scanner::lock();
    const BatteryRecord& r = Scanner::record(i);
    const bool used = r.used;
    const bool ok = r.readOk;
    const bool seen = r.seen;
    const int rssi = r.rssi;
    const int attempts = r.attempts;
    String name = r.name;
    String typeStr = r.data.HardwareInfoClass.batteryTypeString;
    const int32_t cycles = r.data.AbnormalStatisticsResponse.batteryCycles;
    const auto& rt = r.data.RealTimeParameter0Response;
    const int32_t cells[6] = { rt.cellVoltage1, rt.cellVoltage2, rt.cellVoltage3,
                               rt.cellVoltage4, rt.cellVoltage5, rt.cellVoltage6 };
    Scanner::unlock();

    BatteryEntities& e = g_bat[i];
    e.name->setValue(used ? name.c_str() : "");

#if HA_PUBLISH_TYPE
    String t;
    switch (g_optionMode) {
      case OPT_RANGE_TEST: t = String(seen ? rssi : 0); break;
      case OPT_INFO:       t = ok ? String(rssi) + "|" + String(attempts) : String("NotFound"); break;
      default:             t = ok ? typeStr : String("NotFound"); break;
    }
    e.type->setValue(t.c_str());
#endif
#if HA_PUBLISH_CYCLES
    e.cycles->setValue(ok ? cycles : (int32_t)0, true);
#endif
    int32_t sum = 0;
    for (int c = 0; c < 6; c++) {
      int32_t v = ok ? cells[c] : 0;
      sum += v;
      e.cell[c]->setValue(v, true);
    }
    e.voltage->setValue(sum, true);
  }
  g_lastPublishMs = millis();
  if (g_lastPublishMs == 0) g_lastPublishMs = 1;
  g_everPublished = true;
  Serial.println("[HA] Daten gesendet");
}

}  // namespace

namespace Ha {

void begin() {
  g_device.setName(HA_DEVICE_NAME);
  g_device.setSoftwareVersion(FW_VERSION);
  g_device.setManufacturer(HA_DEVICE_MANUFACTURER);
  g_device.setModel(HA_DEVICE_MODEL);
  g_device.enableExtendedUniqueIds();

  g_option.setIcon("mdi:restart");
  g_option.setName("Option");
  g_option.setOptions("BatteryType;None;Range Test;Info");
  g_option.setRetain(true);
  g_option.onCommand(onOption);

  g_resetOrder.setOptions("Keep;Reset");
  g_resetOrder.setRetain(true);
  g_resetOrder.onCommand(onResetOrder);

  g_sleepTimeCounter.setIcon("mdi:sleep");
  g_sleepTimeCounter.setName("Sleep Duration");
  g_sleepTimeCounter.setUnitOfMeasurement("Days");
  g_sleepTimeCounter.setMin(1);
  g_sleepTimeCounter.setMax(90);
  g_sleepTimeCounter.setRetain(true);
  g_sleepTimeCounter.onCommand(onSleepCounter);

  g_foundDevices.setName("Found Devices");
  g_foundDevices.setIcon("mdi:battery-charging-wireless");
  g_wakeUpCounter.setName("Wake up Counter");
  g_wakeUpCounter.setIcon("mdi:counter");

  for (int i = 0; i < HA_MAX_BATTERIES; i++) {
    const String n = String(i + 1);
    const String label = "Battery" + slotLabel(i) + " ";
    BatteryEntities& e = g_bat[i];

    e.name = new HASensor(keep("Bat" + n + "Name"));
    e.name->setName(keep(label + "Name"));
    e.name->setIcon("mdi:battery");
#if HA_PUBLISH_TYPE
    e.type = new HASensor(keep("Bat" + n + "BatteryType"));
    e.type->setName(keep(label + "Type"));
    e.type->setIcon("mdi:battery");
#endif
#if HA_PUBLISH_CYCLES
    e.cycles = new HASensorNumber(keep("Bat" + n + "BatteryCycles"));
    e.cycles->setName(keep(label + "Cycles"));
    e.cycles->setIcon("mdi:battery-sync");
#endif
    e.voltage = new HASensorNumber(keep("Bat" + n + "BatteryVoltage"));
    e.voltage->setName(keep(label + "Voltage"));
    e.voltage->setIcon("mdi:battery");
    e.voltage->setUnitOfMeasurement(HA_VOLTAGE_UNIT);
    for (int c = 0; c < 6; c++) {
      e.cell[c] = new HASensorNumber(keep("Bat" + n + "CellVoltage" + String(c + 1)));
      e.cell[c]->setName(keep(label + "Cell Voltage " + String(c + 1)));
      e.cell[c]->setIcon("mdi:battery");
      e.cell[c]->setUnitOfMeasurement(HA_VOLTAGE_UNIT);
    }
  }

  // Die Strings in Settings bleiben bis zum Neustart unverändert;
  // ArduinoHA speichert nur Zeiger darauf.
  const AppSettings& cfg = Settings::get();
  if (!cfg.mqttEnabled) {
    Serial.println("[HA] MQTT ist abgeschaltet");
    return;
  }
  g_mqtt.onConnected(onConnected);
  if (cfg.mqttUser.length() > 0) {
    g_mqtt.begin(cfg.mqttBroker.c_str(), cfg.mqttPort, cfg.mqttUser.c_str(), cfg.mqttPassword.c_str());
  } else {
    g_mqtt.begin(cfg.mqttBroker.c_str(), cfg.mqttPort);
  }
  Serial.printf("[HA] MQTT-Broker %s:%u\n", cfg.mqttBroker.c_str(), cfg.mqttPort);
}

void loop() {
  if (!enabled() || WiFi.status() != WL_CONNECTED) return;
  g_mqtt.loop();
  if (g_publishPending && g_mqtt.isConnected()) {
    g_publishPending = false;
    publishAll();
  }
}

void requestPublish() { g_publishPending = true; }
bool enabled() { return Settings::get().mqttEnabled; }
bool connected() { return enabled() && g_mqtt.isConnected(); }
bool publishedSince(uint32_t ms) {
  if (!enabled()) return true;
  return g_lastPublishMs != 0 && (int32_t)(g_lastPublishMs - ms) >= 0;
}

}  // namespace Ha
