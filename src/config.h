#pragma once

#include <Arduino.h>

#define FIRMWARE_VERSION "0.1.7"

// POSIX TZ string — DST rule changes are a one-string edit here.
#define TZ_STRING "EST5EDT,M3.2.0,M11.1.0"

// The single button switches to GND, internal pull-up. Short press: OLED
// wake; 5 s hold: WiFi reset. (12/24 h moved to portal settings + HA.)
// If a second button is ever added, GPIO32 is the reserved spot — avoid
// GPIO12 (strapping) and GPIO13 (onboard LED).
constexpr uint8_t PIN_BUTTON = 33;

// I2C addresses
constexpr uint8_t ADDR_7SEG = 0x70;
constexpr uint8_t ADDR_RTC = 0x68;
constexpr uint8_t ADDR_VEML7700 = 0x10;
constexpr uint8_t ADDR_OLED = 0x3C;

constexpr uint32_t DISPLAY_TICK_MS = 250;
constexpr uint32_t LUX_TICK_MS = 500;
constexpr uint32_t BUTTON_LONG_PRESS_MS = 5000;
// Reset warning appears this far into the hold — 3 s early so the OLED
// countdown shows a full 3, 2, 1 before the reset fires.
constexpr uint32_t BUTTON_WARN_MS = 2000;
