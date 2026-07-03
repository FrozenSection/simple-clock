#include "seg_display.h"

#include <Adafruit_LEDBackpack.h>

#include "config.h"

SegDisplay segDisplay;

static Adafruit_7segment seg;

// Digit positions on the 4-digit backpack are 0,1,3,4 — 2 is the colon.
static const uint8_t POS[4] = {0, 1, 3, 4};
static const uint8_t SEG_DASH = 0x40;

bool SegDisplay::begin() {
  if (!seg.begin(ADDR_7SEG)) {
    Serial.println("[7seg] HT16K33 not found");
    return false;
  }
  _present = true;
  seg.clear();
  seg.writeDisplay();
  return true;
}

void SegDisplay::showTime(uint8_t hour, uint8_t minute, bool use24h) {
  if (!_present) return;
  uint8_t d[4] = {(uint8_t)(hour / 10), (uint8_t)(hour % 10),
                  (uint8_t)(minute / 10), (uint8_t)(minute % 10)};
  seg.clear();
  for (int i = 0; i < 4; i++) {
    if (i == 0 && d[0] == 0 && !use24h) continue;  // blank leading zero in 12 h
    seg.writeDigitNum(POS[i], d[i]);
  }
  seg.drawColon(true);
  seg.writeDisplay();
}

void SegDisplay::showConfig() {
  if (!_present) return;
  static const uint8_t SEG_C = 0x39, SEG_n = 0x54, SEG_F = 0x71;
  seg.clear();
  seg.writeDigitRaw(POS[1], SEG_C);
  seg.writeDigitRaw(POS[2], SEG_n);
  seg.writeDigitRaw(POS[3], SEG_F);
  seg.drawColon(false);
  seg.writeDisplay();
}

void SegDisplay::blank() {
  if (!_present) return;
  seg.clear();
  seg.writeDisplay();
}

void SegDisplay::showDashes() {
  if (!_present) return;
  seg.clear();
  for (int i = 0; i < 4; i++) seg.writeDigitRaw(POS[i], SEG_DASH);
  seg.drawColon(false);
  seg.writeDisplay();
}

void SegDisplay::setBrightness(uint8_t level) {
  if (!_present || level > 15 || level == _brightness) return;
  _brightness = level;
  seg.setBrightness(level);
}
