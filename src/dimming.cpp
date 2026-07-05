#include "dimming.h"

#include <Wire.h>

#include "config.h"
#include "settings.h"

AutoDim autoDim;

// VEML7700 registers
static const uint8_t REG_CONFIG = 0x00;
static const uint8_t REG_ALS = 0x04;

// Gain ladder, lowest sensitivity first: 1/8, 1/4, x1, x2 (config bits 12:11),
// with lux-per-count resolution at the fixed 100 ms integration time.
static const uint16_t GAIN_BITS[4] = {0b10, 0b11, 0b00, 0b01};
static const float RES[4] = {0.4608f, 0.2304f, 0.0576f, 0.0288f};

// Step gain up below this raw count, down above (well clear of the 65535 rail).
static const uint16_t ALS_LOW = 100;
static const uint16_t ALS_HIGH = 50000;

// level ≈ CURVE_GAIN * log10(lux + 1), clamped to 0..15.
static const float CURVE_GAIN = 3.75f;
static const float EMA_ALPHA = 0.2f;
static const float DEADBAND = 0.75f;  // steps of hysteresis around current level

void AutoDim::writeConfig() {
  // gain[12:11] | IT=100ms[9:6]=0000 | persistence, interrupts, shutdown all 0
  uint16_t cfg = GAIN_BITS[_gainIdx] << 11;
  Wire.beginTransmission(ADDR_VEML7700);
  Wire.write(REG_CONFIG);
  Wire.write(cfg & 0xFF);
  Wire.write(cfg >> 8);
  Wire.endTransmission();
  _settleTicks = 2;  // let the next integration cycle complete before reading
}

bool AutoDim::readALS(uint16_t &als) {
  Wire.beginTransmission(ADDR_VEML7700);
  Wire.write(REG_ALS);
  if (Wire.endTransmission(false) != 0) {
    _readErrors++;
    return false;
  }
  if (Wire.requestFrom(ADDR_VEML7700, (uint8_t)2) != 2) {
    _readErrors++;
    return false;
  }
  als = Wire.read();
  als |= (uint16_t)Wire.read() << 8;
  return true;
}

bool AutoDim::begin() {
  Wire.beginTransmission(ADDR_VEML7700);
  if (Wire.endTransmission() != 0) {
    Serial.println("[dim] VEML7700 not found — brightness fixed at default");
    return false;
  }
  _present = true;
  _minLevel = settings.minBrightness();
  _blankLux = settings.nightBlankLux();
  _luxScale = settings.luxScale();
  _boost = settings.brightnessBoost();
  writeConfig();
  return true;
}

void AutoDim::loop(uint32_t nowMs) {
  if (!_present || nowMs - _lastRead < LUX_TICK_MS) return;
  _lastRead = nowMs;

  if (_settleTicks > 0) {
    _settleTicks--;
    return;
  }

  uint16_t als;
  if (!readALS(als)) return;

  // One gain step per tick, then wait for the sensor to settle.
  if (als < ALS_LOW && _gainIdx < 3) {
    _gainIdx++;
    writeConfig();
    return;
  }
  if (als > ALS_HIGH && _gainIdx > 0) {
    _gainIdx--;
    writeConfig();
    return;
  }

  float lux = als * RES[_gainIdx] * _luxScale;
  _smoothedLux = (_smoothedLux < 0) ? lux : _smoothedLux + EMA_ALPHA * (lux - _smoothedLux);

  if (_blankLux > 0) {
    if (_smoothedLux < _blankLux) _blanked = true;
    else if (_smoothedLux > _blankLux * 1.2f + 0.5f) _blanked = false;
  } else {
    _blanked = false;
  }

  float target = CURVE_GAIN * log10f(_smoothedLux + 1.0f) + _boost;
  if (target > _level + DEADBAND && _level < 15) {
    _level++;
  } else if (target < _level - DEADBAND && _level > 0) {
    _level--;
  }
}

void AutoDim::setManual(uint8_t level) {
  _manual = true;
  _manualLevel = min(level, (uint8_t)15);
}

void AutoDim::setAuto() { _manual = false; }
