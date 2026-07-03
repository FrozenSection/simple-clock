#pragma once

#include <Arduino.h>

// SSD1306 setup/status screen. Default off; button short press wakes it,
// auto-timeout back to off. Long-press shows the WiFi-reset warning countdown
// from 3 s to the 5 s trigger. QR/AP setup screen arrives with the portal.
class OledUI {
 public:
  bool begin();
  bool present() const { return _present; }
  bool awake() const { return _state != State::OFF; }

  void wake();
  void sleep();
  // Pinned QR + credentials screen for AP mode — no timeout, it's the
  // instruction sheet while someone is mid-setup.
  void showApScreen(const char *ssid, const char *pass, const char *ip);
  // No timestamp parameter on purpose: all OledUI timers are stamped with a
  // fresh millis() after slow I2C renders, so comparing them against the
  // loop-top timestamp underflows. This module reads its own clock.
  void loop();

  // Called every loop while the button is held past the warning threshold.
  void showResetWarning(uint32_t heldMs);
  // Called once when the 5 s hold fires.
  void showResetFired();

 private:
  enum class State { OFF, STATUS, WARNING, RESET_FIRED, AP_SCREEN };

  void renderStatus();

  State _state = State::OFF;
  bool _present = false;
  uint32_t _wakeAt = 0;
  uint32_t _lastRender = 0;
  uint32_t _lastWarnAt = 0;
  uint32_t _lastRemaining = 99;

  static const uint32_t TIMEOUT_MS = 45000;
  static const uint32_t RENDER_MS = 1000;
};

extern OledUI oled;
