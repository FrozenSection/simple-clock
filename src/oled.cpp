#include "oled.h"

#include <Adafruit_SSD1306.h>

#include "config.h"
#include "dimming.h"
#include "mqtt_ha.h"
#include "seg_display.h"
#include "settings.h"
#include "timekeeping.h"
#include "wifi_portal.h"

OledUI oled;

static Adafruit_SSD1306 ssd(128, 64, &Wire);

bool OledUI::begin() {
  if (!ssd.begin(SSD1306_SWITCHCAPVCC, ADDR_OLED)) {
    Serial.println("[oled] SSD1306 not found");
    return false;
  }
  _present = true;
  ssd.clearDisplay();
  ssd.display();
  ssd.ssd1306_command(SSD1306_DISPLAYOFF);
  return true;
}

void OledUI::wake() {
  if (!_present) return;
  ssd.ssd1306_command(SSD1306_DISPLAYON);
  _state = State::STATUS;
  _wakeAt = millis();
  _lastRender = 0;  // render immediately on next loop
}

void OledUI::sleep() {
  if (!_present) return;
  ssd.ssd1306_command(SSD1306_DISPLAYOFF);
  _state = State::OFF;
}

// Short "3m" / "2h" / "5d" age string for the NTP line. Clamped at zero —
// a clock rollback (NTP reject-restore) can briefly make ages negative.
static void formatAge(time_t seconds, char *out, size_t n) {
  if (seconds < 0) seconds = 0;
  if (seconds < 60) snprintf(out, n, "%lds", (long)seconds);
  else if (seconds < 3600) snprintf(out, n, "%ldm", (long)(seconds / 60));
  else if (seconds < 86400) snprintf(out, n, "%ldh", (long)(seconds / 3600));
  else snprintf(out, n, "%ldd", (long)(seconds / 86400));
}

// Pure diagnostics — deliberately no clock here; the giant red one is
// adjacent. Yellow strip: identity. Blue zone: five lines of health.
void OledUI::renderStatus() {
  ssd.clearDisplay();
  ssd.setTextColor(SSD1306_WHITE);
  ssd.setTextWrap(false);
  ssd.setTextSize(1);

  ssd.setCursor(0, 4);
  ssd.printf("Simple Clock v%s", FIRMWARE_VERSION);

  ssd.setCursor(0, 16);
  if (portal.connected()) {
    ssd.printf("%.13s %ddBm", settings.wifiSsid().c_str(), portal.rssi());
  } else if (portal.apMode()) {
    ssd.print("WiFi: setup mode");
  } else {
    ssd.print("WiFi: connecting...");
  }

  ssd.setCursor(0, 24);
  if (portal.connected() || portal.apMode()) {
    ssd.printf("IP %s", portal.ipString().c_str());
  } else {
    ssd.print("IP --");
  }

  ssd.setCursor(0, 32);
  if (!mqttHA.enabled()) {
    ssd.print("MQTT: off");
  } else {
    ssd.printf("MQTT: %s", mqttHA.connected() ? "connected" : "connecting");
  }

  ssd.setCursor(0, 40);
  const char *zone = timekeeping.tzAbbrev();
  if (timekeeping.ntpSynced()) {
    char age[8];
    formatAge(time(nullptr) - timekeeping.lastSyncAt(), age, sizeof(age));
    ssd.printf("NTP %s ago %+lds %s", age, timekeeping.lastDrift(), zone);
  } else {
    ssd.printf("NTP: not synced %s", zone);
  }

  ssd.setCursor(0, 48);
  if (!segDisplay.enabled()) {
    ssd.printf("Lux %.0f  display OFF", autoDim.lux());
  } else if (autoDim.displayOff()) {
    ssd.printf("Lux %.0f  night blank", autoDim.lux());
  } else {
    ssd.printf("Lux %.0f  bri %d/15%s", autoDim.lux(), autoDim.level(),
               autoDim.isManual() ? " M" : "");
  }

  ssd.setCursor(0, 56);
  char up[8];
  formatAge(esp_timer_get_time() / 1000000LL, up, sizeof(up));
  ssd.printf("Up %s  %uk free", up, ESP.getFreeHeap() / 1024);

  ssd.display();
}

// Text-only setup screen. No QR: this panel is the dual-color SSD1306
// variant — a separate yellow strip (rows 0-15) and blue area (rows 16-63)
// with a physical gap between them, which breaks any QR spanning the
// boundary (and the blue zone alone is too short for a WIFI: payload).
// Instead, lean into the zones: yellow header, big credentials in blue.
void OledUI::showApScreen(const char *ssid, const char *pass, const char *ip) {
  if (!_present) return;
  ssd.ssd1306_command(SSD1306_DISPLAYON);
  _state = State::AP_SCREEN;

  ssd.clearDisplay();
  ssd.setTextColor(SSD1306_WHITE);
  ssd.setTextWrap(false);

  // Yellow strip: header
  ssd.setTextSize(1);
  ssd.setCursor(0, 4);
  ssd.print("Setup - join WiFi:");

  // Blue zone: credentials big enough to read from the couch
  ssd.setTextSize(2);
  ssd.setCursor(0, 18);
  ssd.print(ssid);
  ssd.setCursor(0, 36);
  ssd.print(pass);

  ssd.setTextSize(1);
  ssd.setCursor(0, 56);
  ssd.printf("browse to %s", ip);
  ssd.display();
}

void OledUI::showResetWarning(uint32_t heldMs) {
  if (!_present) return;
  _lastWarnAt = millis();
  uint32_t remaining = (BUTTON_LONG_PRESS_MS > heldMs)
                           ? (BUTTON_LONG_PRESS_MS - heldMs + 999) / 1000
                           : 0;
  if (_state == State::WARNING && remaining == _lastRemaining) return;
  if (_state != State::WARNING) {
    ssd.ssd1306_command(SSD1306_DISPLAYON);
    _state = State::WARNING;
  }
  _lastRemaining = remaining;
  ssd.clearDisplay();
  ssd.setTextColor(SSD1306_WHITE);
  ssd.setTextSize(1);
  ssd.setCursor(0, 8);
  ssd.print("Keep holding to");
  ssd.setCursor(0, 20);
  ssd.print("RESET WiFi setup");
  ssd.setTextSize(2);
  ssd.setCursor(56, 40);
  ssd.printf("%lu", (unsigned long)remaining);
  ssd.display();
  _wakeAt = millis();
}

void OledUI::showResetFired() {
  if (!_present) return;
  ssd.ssd1306_command(SSD1306_DISPLAYON);
  _state = State::RESET_FIRED;
  ssd.clearDisplay();
  ssd.setTextColor(SSD1306_WHITE);
  ssd.setTextSize(1);
  ssd.setCursor(0, 24);
  ssd.print("WiFi settings cleared");
  ssd.setCursor(0, 36);
  ssd.print("Rebooting to setup...");
  ssd.display();
  _wakeAt = millis();
}

void OledUI::loop() {
  uint32_t nowMs = millis();
  if (!_present || _state == State::OFF) return;
  if (_state == State::AP_SCREEN) return;  // pinned; static content, no timeout

  // A canceled warning (no showResetWarning calls anymore = button released
  // early) falls back to the status page.
  if (_state == State::WARNING) {
    if (nowMs - _lastWarnAt < 300) return;
    _state = State::STATUS;
    _lastRemaining = 99;
    _lastRender = 0;
  }

  if (_state == State::RESET_FIRED && nowMs - _wakeAt >= 3000) {
    _state = State::STATUS;
    _lastRender = 0;
  }

  if (nowMs - _wakeAt >= TIMEOUT_MS) {
    sleep();
    return;
  }
  if (_state == State::STATUS && nowMs - _lastRender >= RENDER_MS) {
    _lastRender = nowMs;
    renderStatus();
  }
}
