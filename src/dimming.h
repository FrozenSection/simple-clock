#pragma once

#include <Arduino.h>

// VEML7700-driven auto-dim with a log curve and a deadband so borderline
// light levels can't make the display flicker between steps. Curve constants
// become MQTT-tunable later.
//
// Talks to the sensor with raw register reads — one short I2C transaction per
// tick — instead of Adafruit's autoLux(), which blocks the loop for up to
// seconds walking its gain ladder and produced flaky repeated-start bursts on
// this bus. Gain is adjusted one step per tick; integration time is fixed at
// 100 ms (0.03 lux resolution at max gain, ~30k lux ceiling at min).
class AutoDim {
 public:
  bool begin();
  bool present() const { return _present; }
  void loop(uint32_t nowMs);

  uint8_t level() const {
    return _manual ? _manualLevel : max(_level, _minLevel);
  }
  float lux() const { return _smoothedLux; }
  uint32_t readErrors() const { return _readErrors; }

  // Night-blank: below the lux threshold (auto mode only) the 7-seg goes
  // fully dark. Threshold 0 disables. Unblank has a +20% band so a
  // borderline room can't strobe the display.
  bool displayOff() const { return !_manual && _blanked; }
  void setMinLevel(uint8_t v) { _minLevel = min(v, (uint8_t)15); }
  void setBlankLux(float v) { _blankLux = max(v, 0.0f); }
  // PETG-window compensation — applied at read time, so smoothed lux, the
  // night-blank threshold, and everything published all speak room-true lux.
  void setLuxScale(float v) { _luxScale = constrain(v, 0.1f, 5.0f); }
  // Output-side curve shift: same room lux, brighter (or dimmer) display.
  // For tinted cover panels; doesn't touch lux readings or thresholds.
  void setBoost(int8_t v) { _boost = constrain(v, (int8_t)-5, (int8_t)5); }

  void setManual(uint8_t level);  // serial 'b' command / MQTT override later
  void setAuto();
  bool isManual() const { return _manual; }

 private:
  void writeConfig();
  bool readALS(uint16_t &als);

  bool _present = false;
  bool _manual = false;
  uint8_t _manualLevel = 15;
  uint8_t _level = 8;
  uint8_t _gainIdx = 0;  // index into gain ladder, lowest sensitivity first
  uint8_t _settleTicks = 0;
  uint8_t _minLevel = 0;
  float _blankLux = 0;
  float _luxScale = 1.0f;
  int8_t _boost = 0;
  bool _blanked = false;
  float _smoothedLux = -1;
  uint32_t _lastRead = 0;
  uint32_t _readErrors = 0;
};

extern AutoDim autoDim;
