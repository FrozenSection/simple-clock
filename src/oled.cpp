#include "oled.h"

#include <Adafruit_SSD1306.h>

#include "config.h"
#include "dimming.h"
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

void OledUI::renderStatus() {
  struct tm lt;
  bool valid = timekeeping.localTime(lt);

  ssd.clearDisplay();
  ssd.setTextColor(SSD1306_WHITE);

  ssd.setTextSize(1);
  ssd.setCursor(0, 0);
  ssd.printf("Simple Clock - v%s", FIRMWARE_VERSION);

  ssd.setTextSize(2);
  ssd.setCursor(0, 16);
  if (valid) {
    ssd.printf("%02d:%02d:%02d", lt.tm_hour, lt.tm_min, lt.tm_sec);
  } else {
    ssd.print("--:--:--");
  }

  ssd.setTextSize(1);
  ssd.setCursor(0, 40);
  if (portal.connected()) {
    ssd.printf("%s %ddBm", portal.ipString().c_str(), portal.rssi());
  } else if (portal.apMode()) {
    ssd.print("WiFi: setup mode");
  } else {
    ssd.print("WiFi: connecting...");
  }
  ssd.setCursor(0, 52);
  ssd.printf("Lux %.0f  bri %d/15%s", autoDim.lux(), autoDim.level(),
             autoDim.isManual() ? " M" : "");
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
