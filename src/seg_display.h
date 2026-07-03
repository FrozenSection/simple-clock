#pragma once

#include <Arduino.h>

class SegDisplay {
 public:
  bool begin();
  bool present() const { return _present; }

  // hour is already in display form (1-12 or 0-23); 24 h mode pads a leading
  // zero, 12 h mode blanks it. Colon is always solid.
  void showTime(uint8_t hour, uint8_t minute, bool use24h);
  void showDashes();  // time not valid yet
  void blank();       // night-blank: display fully dark
  void showConfig();  // "CnF" while in AP/portal mode (C, n, F have no
                      // digit lookalikes; S≡5 and G≈6 ruled out SEt/CnfG)
  void setBrightness(uint8_t level);  // 0-15

 private:
  bool _present = false;
  uint8_t _brightness = 255;  // force first write
};

extern SegDisplay segDisplay;
