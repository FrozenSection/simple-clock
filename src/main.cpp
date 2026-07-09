#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_task_wdt.h>

#include "buttons.h"
#include "config.h"
#include "dimming.h"
#include "eventlog.h"
#include "mqtt_ha.h"
#include "oled.h"
#include "seg_display.h"
#include "settings.h"
#include "timekeeping.h"
#include "wifi_portal.h"

static Button button(PIN_BUTTON, BUTTON_LONG_PRESS_MS);

static void scanI2C() {
  Serial.print("[i2c] found:");
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) Serial.printf(" 0x%02X", addr);
  }
  Serial.println();
}

static void probeI2C();
static void updateDisplay();

// Bench/diagnostic serial commands (USB only; the deployed clock is driven
// by the portal and HA):
//   T<epoch>  set time from UTC epoch seconds (e.g. T1751500000)
//   f         toggle 12/24 h format
//   b<0-15>   manual brightness override
//   a         back to auto brightness
//   s         status
//   p         raw I2C probe
//   n         network probe (DNS + MQTT broker TCP)
static void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;

  char cmd = line[0];
  if (cmd == 'T' || cmd == 't') {
    time_t epoch = strtoul(line.c_str() + 1, nullptr, 10);
    if (epoch > 1700000000) {
      timekeeping.setUtcEpoch(epoch);
    } else {
      Serial.println("[cmd] bad epoch — try T<utc epoch seconds>");
    }
  } else if (cmd == 'f') {
    settings.setUse24h(!settings.use24h());
    Serial.printf("[cmd] format now %s\n", settings.use24h() ? "24h" : "12h");
    updateDisplay();
  } else if (cmd == 'b') {
    int level = atoi(line.c_str() + 1);
    autoDim.setManual(constrain(level, 0, 15));
    Serial.printf("[cmd] manual brightness %d\n", autoDim.level());
  } else if (cmd == 'a') {
    autoDim.setAuto();
    Serial.println("[cmd] auto brightness");
  } else if (cmd == 's') {
    struct tm lt;
    Serial.printf("[status] fw %s | time %s | lux %.1f | brightness %d (%s) | 12/24: %s | i2c errs %lu\n",
                  FIRMWARE_VERSION,
                  timekeeping.localTime(lt) ? "valid" : "NOT SET",
                  autoDim.lux(), autoDim.level(),
                  autoDim.isManual() ? "manual" : "auto",
                  settings.use24h() ? "24h" : "12h",
                  (unsigned long)autoDim.readErrors());
    if (timekeeping.timeValid()) {
      timekeeping.localTime(lt);
      Serial.printf("[status] local %02d:%02d:%02d\n", lt.tm_hour, lt.tm_min, lt.tm_sec);
    }
  } else if (cmd == 'p') {
    probeI2C();
  } else if (cmd == 'l') {
    Serial.print(eventLogText());
  } else if (cmd == 'n') {
    IPAddress ip;
    bool dnsOk = WiFi.hostByName("pool.ntp.org", ip);
    Serial.printf("[net] DNS pool.ntp.org -> %s\n",
                  dnsOk ? ip.toString().c_str() : "FAILED");
    if (settings.mqttConfigured()) {
      WiFiClient probe;
      bool open = probe.connect(settings.mqttHost().c_str(),
                                settings.mqttPort(), 3000);
      Serial.printf("[net] TCP %s:%u -> %s\n", settings.mqttHost().c_str(),
                    settings.mqttPort(), open ? "OPEN" : "closed/timeout");
      probe.stop();
    }
  } else {
    Serial.println("[cmd] T<epoch> | f | b<0-15> | a | s | p | n | l");
  }
}

// Raw read probes: register read with repeated start vs. full stop, against
// the VEML7700 (16-bit regs) and DS3231 (8-bit regs).
static void probeRead(uint8_t addr, uint8_t reg, uint8_t n, bool repStart) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  uint8_t werr = Wire.endTransmission(!repStart);
  uint8_t got = Wire.requestFrom(addr, n);
  Serial.printf("[probe] 0x%02X reg 0x%02X %s: endTx=%u got=%u:", addr, reg,
                repStart ? "repstart" : "stop", werr, got);
  while (Wire.available()) Serial.printf(" %02X", Wire.read());
  Serial.println();
}

static void probeI2C() {
  probeRead(ADDR_VEML7700, 0x04, 2, true);   // ALS data, repeated start
  probeRead(ADDR_VEML7700, 0x04, 2, false);  // ALS data, stop first
  probeRead(ADDR_VEML7700, 0x00, 2, true);   // config reg
  probeRead(ADDR_RTC, 0x00, 3, true);        // DS3231 sec/min/hour
  probeRead(ADDR_RTC, 0x00, 3, false);
}

static void updateDisplay() {
  if (portal.apMode()) {
    segDisplay.showConfig();
    return;
  }
  struct tm lt;
  if (!timekeeping.localTime(lt)) {
    segDisplay.showDashes();
    return;
  }
  uint8_t hour = lt.tm_hour;
  if (!settings.use24h()) {
    hour = hour % 12;
    if (hour == 0) hour = 12;
  }
  segDisplay.showTime(hour, lt.tm_min, settings.use24h());
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);  // a partial serial line must not stall the loop
  delay(200);
  Serial.printf("\n[boot] Simple Clock fw %s\n", FIRMWARE_VERSION);

#ifdef PIN_I2C_POWER
  // Feather V2: STEMMA QT power rail is switched — must be on before any
  // I2C traffic or the QT devices simply aren't there.
  pinMode(PIN_I2C_POWER, OUTPUT);
  digitalWrite(PIN_I2C_POWER, HIGH);
  delay(10);
#endif

  Wire.begin();
  scanI2C();

  settings.begin();
  logEvent("boot fw %s (#%lu, reset: %s)", FIRMWARE_VERSION,
           (unsigned long)settings.bumpBootCount(), resetReasonName());

  // Task watchdog: a hard-hung loop is the worst failure a clock can have
  // (frozen wrong time forever). 30 s stall -> panic reboot, RTC restores
  // correct time within seconds, and the reset reason names the culprit.
  esp_task_wdt_init(30, true);
  esp_task_wdt_add(NULL);

  segDisplay.begin();
  timekeeping.begin();
  autoDim.begin();
  oled.begin();
  button.begin();
  portal.begin();
  if (!portal.apMode()) mqttHA.begin();

  if (portal.apMode()) {
    oled.showApScreen(AP_SSID, AP_PASS, portal.ipString().c_str());
  }

  updateDisplay();
  Serial.println("[boot] ready — commands: T<epoch> | f | b<0-15> | a | s | p | n");
}

void loop() {
  esp_task_wdt_reset();
  uint32_t now = millis();

  button.loop(now);
  autoDim.loop(now);
  portal.loop();
  timekeeping.loop();
  if (portal.connected()) mqttHA.loop();  // no broker attempts while WiFi is down

  if (button.shortPressed() && !portal.apMode()) {
    Serial.printf("[btn] short press — OLED %s\n", oled.awake() ? "sleep" : "wake");
    if (oled.awake()) {
      oled.sleep();
    } else {
      oled.wake();
    }
  }
  static bool resetFired = false;
  uint32_t held;
  bool heldNow = button.heldMs(now, held);
  if (!heldNow) resetFired = false;
  if (button.longPressed() && !portal.apMode()) {
    resetFired = true;
    logEvent("WiFi reset via button long-press");
    oled.showResetFired();
    delay(1500);         // let the message land before the reboot
    portal.wifiReset();  // clears WiFi creds only + restarts into AP mode
  }
  if (heldNow && !resetFired && held >= BUTTON_WARN_MS && !portal.apMode()) {
    oled.showResetWarning(held);
  }
  oled.loop();

  static uint32_t lastTick = 0;
  if (now - lastTick >= DISPLAY_TICK_MS) {
    lastTick = now;
    if (!segDisplay.enabled() || autoDim.displayOff()) {
      segDisplay.blank();
    } else {
      segDisplay.setBrightness(autoDim.level());
      updateDisplay();
    }
  }

  handleSerial();
}
