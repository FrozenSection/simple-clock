#include "buttons.h"

void Button::begin() { pinMode(_pin, INPUT_PULLUP); }

void Button::loop(uint32_t nowMs) {
  bool raw = digitalRead(_pin) == LOW;
  if (raw != _lastRaw) {
    _lastRaw = raw;
    _lastEdge = nowMs;
  }
  if (nowMs - _lastEdge < DEBOUNCE_MS || raw == _stable) {
    // While held, check for long press.
    if (_stable && _longPressMs && !_longFired && nowMs - _pressedAt >= _longPressMs) {
      _longFired = true;
      _longEvent = true;
    }
    return;
  }

  _stable = raw;
  if (_stable) {
    _pressedAt = nowMs;
    _longFired = false;
  } else if (!_longFired && nowMs - _pressedAt < SHORT_PRESS_MAX_MS) {
    _shortEvent = true;
  }
}

bool Button::shortPressed() {
  bool e = _shortEvent;
  _shortEvent = false;
  return e;
}

bool Button::longPressed() {
  bool e = _longEvent;
  _longEvent = false;
  return e;
}

bool Button::heldMs(uint32_t nowMs, uint32_t &ms) const {
  if (!_stable) return false;
  ms = nowMs - _pressedAt;
  return true;
}
