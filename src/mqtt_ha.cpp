#include "mqtt_ha.h"

#include <ArduinoHA.h>
#include <WiFi.h>

#include "config.h"
#include "dimming.h"
#include "eventlog.h"
#include "seg_display.h"
#include "settings.h"
#include "timekeeping.h"

MqttHA mqttHA;

static WiFiClient net;
static HADevice device;
static HAMqtt mqtt(net, device, 22);

// ArduinoHA stores the broker host/user/pass POINTERS, not copies — these
// must outlive mqtt.begin(), so keep them in statics (a temporary String's
// c_str() here becomes a dangling hostname and DNS fails on garbage).
static String brokerHost, brokerUser, brokerPass;

// Controls
static HANumber numBrightness("brightness");
static HASwitch swDisplay("display");
static HASwitch swAuto("auto_dim");
static HASwitch sw24("format_24h");
static HAButton btnSync("sync_now");
static HANumber numMinBright("min_brightness");
static HANumber numNightLux("night_blank_lux", HANumber::PrecisionP1);
static HANumber numLuxScale("lux_scale", HANumber::PrecisionP2);
static HANumber numBoost("brightness_boost");
static HAButton btnRestart("restart");

// Sensors
static HASensorNumber sRssi("rssi", HASensorNumber::PrecisionP0);
static HASensorNumber sLux("lux", HASensorNumber::PrecisionP1);
static HASensorNumber sBright("brightness_now", HASensorNumber::PrecisionP0);
static HASensorNumber sUptime("uptime", HASensorNumber::PrecisionP0);
static HASensorNumber sDrift("rtc_drift", HASensorNumber::PrecisionP0);
static HASensor sLastSync("last_sync");
static HASensor sTimezone("timezone");
static HASensor sClockTime("clock_time");
static HABinarySensor bRtcBattery("rtc_battery");

static void onBrightness(HANumeric value, HANumber *sender) {
  if (!value.isSet()) return;
  uint8_t v = value.toUInt8();
  autoDim.setManual(v);
  sender->setState(value);
  swAuto.setState(false);
  Serial.printf("[mqtt] brightness override %u\n", v);
}

static void onDisplay(bool state, HASwitch *sender) {
  segDisplay.setEnabled(state);
  sender->setState(state);
  Serial.printf("[mqtt] display %s\n", state ? "on" : "off");
}

static void onAuto(bool state, HASwitch *sender) {
  if (state) {
    autoDim.setAuto();
  } else {
    autoDim.setManual(autoDim.level());
    numBrightness.setState((int32_t)autoDim.level());
  }
  sender->setState(state);
  Serial.printf("[mqtt] auto dim %s\n", state ? "on" : "off");
}

static void on24h(bool state, HASwitch *sender) {
  settings.setUse24h(state);
  sender->setState(state);
  Serial.printf("[mqtt] format %s\n", state ? "24h" : "12h");
}

static void onSyncNow(HAButton *) {
  timekeeping.forceSync();
}

static void onRestart(HAButton *) {
  logEvent("restart requested via HA");
  delay(300);  // let the log line and MQTT ack out
  ESP.restart();
}

static void onMinBright(HANumeric value, HANumber *sender) {
  if (!value.isSet()) return;
  uint8_t v = value.toUInt8();
  settings.setMinBrightness(v);
  autoDim.setMinLevel(v);
  sender->setState(value);
  Serial.printf("[mqtt] min brightness %u\n", v);
}

static void onNightLux(HANumeric value, HANumber *sender) {
  if (!value.isSet()) return;
  float v = value.toFloat();
  settings.setNightBlankLux(v);
  autoDim.setBlankLux(v);
  sender->setState(value);
  Serial.printf("[mqtt] night blank below %.1f lux\n", v);
}

static void onLuxScale(HANumeric value, HANumber *sender) {
  if (!value.isSet()) return;
  float v = value.toFloat();
  settings.setLuxScale(v);
  autoDim.setLuxScale(settings.luxScale());
  sender->setState(value);
  Serial.printf("[mqtt] lux scale %.2f\n", settings.luxScale());
}

static void onBoost(HANumeric value, HANumber *sender) {
  if (!value.isSet()) return;
  int8_t v = value.toInt8();
  settings.setBrightnessBoost(v);
  autoDim.setBoost(settings.brightnessBoost());
  sender->setState(value);
  Serial.printf("[mqtt] brightness boost %+d\n", settings.brightnessBoost());
}

static void onConnected() {
  Serial.println("[mqtt] connected to broker");
  // Reflect current device state into HA once per connection, and populate
  // sensors immediately — waiting for the 60s tick leaves entities
  // "unknown" after every (re)connect, since states aren't retained.
  mqttHA.syncControlStates();
  mqttHA.publishNow();
}

void MqttHA::begin() {
  if (!settings.mqttConfigured()) {
    Serial.println("[mqtt] no broker configured — MQTT off");
    return;
  }
  _enabled = true;

  static byte mac[6];
  WiFi.macAddress(mac);
  device.setUniqueId(mac, sizeof(mac));
  device.setName("Simple Clock");
  device.setModel("Under-TV Clock");
  device.setManufacturer("Scott");
  device.setSoftwareVersion(FIRMWARE_VERSION);
  device.enableSharedAvailability();
  device.enableLastWill();

  numBrightness.setName("Brightness override");
  numBrightness.setIcon("mdi:brightness-6");
  numBrightness.setMin(0);
  numBrightness.setMax(15);
  numBrightness.setStep(1);
  numBrightness.onCommand(onBrightness);

  // Movie-night switch: OFF blanks the 7-seg; auto-dim keeps running
  // underneath so brightness is right the moment it comes back.
  swDisplay.setName("Display");
  swDisplay.setIcon("mdi:clock-digital");
  swDisplay.onCommand(onDisplay);

  swAuto.setName("Auto brightness");
  swAuto.setIcon("mdi:brightness-auto");
  swAuto.onCommand(onAuto);

  sw24.setName("24-hour format");
  sw24.setIcon("mdi:hours-24");
  sw24.onCommand(on24h);

  btnSync.setName("Sync time now");
  btnSync.setIcon("mdi:clock-check");
  btnSync.onCommand(onSyncNow);

  btnRestart.setName("Restart");
  btnRestart.setDeviceClass("restart");
  btnRestart.onCommand(onRestart);

  numMinBright.setName("Min brightness");
  numMinBright.setIcon("mdi:brightness-4");
  numMinBright.setMin(0);
  numMinBright.setMax(15);
  numMinBright.setStep(1);
  numMinBright.onCommand(onMinBright);

  numNightLux.setName("Night blank below lux");
  numNightLux.setIcon("mdi:weather-night");
  numNightLux.setMin(0);
  numNightLux.setMax(100);
  numNightLux.setStep(0.5);
  numNightLux.onCommand(onNightLux);

  // PETG-window compensation: set so the lux sensor matches a phone
  // light-meter held beside the clock, once, after final assembly.
  numLuxScale.setName("Lux scale factor");
  numLuxScale.setIcon("mdi:tune-variant");
  numLuxScale.setMin(0.1);
  numLuxScale.setMax(5);
  numLuxScale.setStep(0.05);
  numLuxScale.onCommand(onLuxScale);

  // Output-side curve shift for the tinted cover panel: same room lux,
  // brighter display. Lux readings and thresholds stay honest.
  numBoost.setName("Brightness boost");
  numBoost.setIcon("mdi:brightness-7");
  numBoost.setMin(-5);
  numBoost.setMax(5);
  numBoost.setStep(1);
  numBoost.onCommand(onBoost);

  sRssi.setName("WiFi signal");
  sRssi.setDeviceClass("signal_strength");
  sRssi.setUnitOfMeasurement("dBm");

  sLux.setName("Ambient light");
  sLux.setDeviceClass("illuminance");
  sLux.setUnitOfMeasurement("lx");

  sBright.setName("Current brightness");
  sBright.setIcon("mdi:brightness-5");

  sUptime.setName("Uptime");
  sUptime.setDeviceClass("duration");
  sUptime.setUnitOfMeasurement("s");

  sDrift.setName("RTC drift at last sync");
  sDrift.setIcon("mdi:clock-fast");
  sDrift.setUnitOfMeasurement("s");

  sLastSync.setName("Last NTP sync");
  sLastSync.setDeviceClass("timestamp");

  sTimezone.setName("Timezone");
  sTimezone.setIcon("mdi:map-clock");

  // The clock's own displayed time, as a timestamp entity — lets HA audit
  // the one thing this device exists to produce (alert if it diverges from
  // HA's now() by more than a few seconds).
  sClockTime.setName("Clock time");
  sClockTime.setDeviceClass("timestamp");

  // ON = the RTC lost time while unpowered — a first boot, or a dead CR1220
  // during an outage. device_class battery renders it as a low-battery alert.
  bRtcBattery.setName("RTC battery");
  bRtcBattery.setDeviceClass("battery");

  mqtt.onConnected(onConnected);
  brokerHost = settings.mqttHost();
  brokerUser = settings.mqttUser();
  brokerPass = settings.mqttPass();
  mqtt.begin(brokerHost.c_str(), settings.mqttPort(),
             brokerUser.length() ? brokerUser.c_str() : nullptr,
             brokerPass.length() ? brokerPass.c_str() : nullptr);
  Serial.printf("[mqtt] configured for %s:%u\n", brokerHost.c_str(),
                settings.mqttPort());
}

bool MqttHA::connected() const {
  return _enabled && mqtt.isConnected();
}

void MqttHA::publishNow() {
  if (!connected()) return;
  _lastPublish = millis();
  publishSensors();
}

void MqttHA::syncControlStates() {
  if (!connected()) return;
  numBrightness.setState((int32_t)autoDim.level(), true);
  swAuto.setState(!autoDim.isManual(), true);
  sw24.setState(settings.use24h(), true);
  numMinBright.setState((int32_t)settings.minBrightness(), true);
  numNightLux.setState(settings.nightBlankLux(), true);
  numLuxScale.setState(settings.luxScale(), true);
  numBoost.setState((int32_t)settings.brightnessBoost(), true);
  swDisplay.setState(segDisplay.enabled(), true);
  bRtcBattery.setState(timekeeping.rtcLostPower(), true);
}

void MqttHA::publishSensors() {
  sRssi.setValue((int32_t)WiFi.RSSI());
  sLux.setValue(autoDim.lux());
  sBright.setValue((int32_t)(autoDim.displayOff() ? 0 : autoDim.level()));
  sUptime.setValue((int32_t)(esp_timer_get_time() / 1000000LL));

  // Every cycle, not on-change: states aren't retained on the broker, so a
  // change-only publish can strand an entity at "unknown" (the original
  // Timezone bug). tzname pointer is persistent — safe to hand to ArduinoHA.
  const char *zone = timekeeping.tzAbbrev();
  if (zone[0]) sTimezone.setValue(zone);

  if (timekeeping.timeValid()) {
    // static: HASensor keeps the pointer it's given, not a copy.
    static char isoNow[28];
    time_t now = time(nullptr);
    struct tm lt;
    localtime_r(&now, &lt);
    strftime(isoNow, sizeof(isoNow), "%FT%T%z", &lt);
    sClockTime.setValue(isoNow);
  }

  if (timekeeping.ntpSynced()) {
    // static: HASensor keeps the pointer it's given, not a copy.
    static char iso[24];
    time_t syncAt = timekeeping.lastSyncAt();
    struct tm utc;
    gmtime_r(&syncAt, &utc);
    strftime(iso, sizeof(iso), "%FT%TZ", &utc);
    sLastSync.setValue(iso);
    sDrift.setValue((int32_t)timekeeping.lastDrift());
  }
}

static const char *stateName(int8_t s) {
  switch (s) {
    case HAMqtt::StateConnectionTimeout: return "connection timeout";
    case HAMqtt::StateConnectionLost: return "connection lost";
    case HAMqtt::StateConnectionFailed: return "connection failed";
    case HAMqtt::StateDisconnected: return "disconnected";
    case HAMqtt::StateConnected: return "connected";
    case HAMqtt::StateBadProtocol: return "bad protocol";
    case HAMqtt::StateBadClientId: return "bad client id";
    case HAMqtt::StateUnavailable: return "broker unavailable";
    case HAMqtt::StateBadCredentials: return "BAD CREDENTIALS";
    case HAMqtt::StateUnauthorized: return "UNAUTHORIZED";
    default: return "connecting";
  }
}

void MqttHA::loop() {
  if (!_enabled) return;
  mqtt.loop();

  static int8_t lastState = 99;
  int8_t state = (int8_t)mqtt.getState();
  if (state != lastState) {
    lastState = state;
    Serial.printf("[mqtt] state: %s\n", stateName(state));
  }
  // Event-log only the connected/disconnected transitions — per-retry state
  // churn during a broker outage would flood the ring buffer.
  static bool lastConn = false;
  bool conn = mqtt.isConnected();
  if (conn != lastConn) {
    lastConn = conn;
    logEvent("MQTT %s", conn ? "connected" : "disconnected");
  }

  if (!conn) return;

  uint32_t now = millis();
  if (now - _lastPublish >= PUBLISH_MS) {
    _lastPublish = now;
    publishSensors();
  }
}
