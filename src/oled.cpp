#include "oled.h"

#include <Adafruit_SSD1306.h>

#include "config.h"
#include "dimming.h"
#include "settings.h"
#include "timekeeping.h"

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
  ssd.printf("Under-TV Clock %s", FIRMWARE_VERSION);

  ssd.setTextSize(2);
  ssd.setCursor(0, 16);
  if (valid) {
    ssd.printf("%02d:%02d:%02d", lt.tm_hour, lt.tm_min, lt.tm_sec);
  } else {
    ssd.print("--:--:--");
  }

  ssd.setTextSize(1);
  ssd.setCursor(0, 40);
  ssd.print("WiFi: not configured");
  ssd.setCursor(0, 52);
  ssd.printf("Lux %.0f  bri %d/15%s", autoDim.lux(), autoDim.level(),
             autoDim.isManual() ? " M" : "");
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
  ssd.print("(portal not built yet)");
  ssd.display();
  _wakeAt = millis();
}

void OledUI::loop() {
  uint32_t nowMs = millis();
  if (!_present || _state == State::OFF) return;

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
