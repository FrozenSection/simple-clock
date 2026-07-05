#pragma once

#include <Arduino.h>

// Home Assistant integration over MQTT discovery (ArduinoHA). Entities are
// auto-created on the HA side. Controls: brightness override, auto/manual
// switch, 24-hour switch, sync-now button, min-brightness and night-blank-lux
// knobs. Sensors: RSSI, lux, current brightness, uptime, last NTP sync, RTC
// drift. Disabled entirely when no broker host is configured.
class MqttHA {
 public:
  void begin();
  void loop();
  bool enabled() const { return _enabled; }
  bool connected() const;
  void publishNow();  // immediate sensor publish (used on connect)
  // Republish control-entity states (after a live portal edit changes
  // settings behind HA's back). No-op when not connected.
  void syncControlStates();

 private:
  void publishSensors();

  bool _enabled = false;
  uint32_t _lastPublish = 0;

  static const uint32_t PUBLISH_MS = 60000;
};

extern MqttHA mqttHA;
