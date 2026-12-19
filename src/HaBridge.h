#pragma once
// Anbindung an Home Assistant per MQTT (ArduinoHA, MQTT-Discovery).

#include <Arduino.h>

namespace Ha {
  void begin();
  void loop();                       // regelmäßig aus loop() aufrufen
  void requestPublish();             // alle Werte beim nächsten loop() senden
  bool enabled();
  bool connected();
  bool publishedSince(uint32_t ms);  // wurde nach millis()==ms gesendet?
}
