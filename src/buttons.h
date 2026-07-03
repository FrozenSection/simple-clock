#pragma once

#include <Arduino.h>

// Debounced button on a pull-up input (pressed = LOW). Short press fires on
// release; long press fires once while still held, and suppresses the
// short-press event for that hold.
class Button {
 public:
  explicit Button(uint8_t pin, uint32_t longPressMs = 0)
      : _pin(pin), _longPressMs(longPressMs) {}

  void begin();
  void loop(uint32_t nowMs);

  bool shortPressed();  // true once per short press
  bool longPressed();   // true once per long press
  // True while held; ms = hold duration. Takes the caller's timestamp so all
  // button math shares one clock source.
  bool heldMs(uint32_t nowMs, uint32_t &ms) const;

 private:
  uint8_t _pin;
  uint32_t _longPressMs;
  bool _stable = false;  // debounced state, true = pressed
  bool _lastRaw = false;
  uint32_t _lastEdge = 0;
  uint32_t _pressedAt = 0;
  bool _longFired = false;
  bool _shortEvent = false;
  bool _longEvent = false;

  static const uint32_t DEBOUNCE_MS = 30;
  // Releases after this count as an aborted long hold, not a short press.
  static const uint32_t SHORT_PRESS_MAX_MS = 1000;
};
