#pragma once

#include <Arduino.h>

#define FIRMWARE_VERSION "0.1.4"

// POSIX TZ string — DST rule changes are a one-string edit here.
#define TZ_STRING "EST5EDT,M3.2.0,M11.1.0"

// Buttons switch to GND, internal pull-ups. Avoid GPIO12 (strapping) and
// GPIO13 (onboard LED).
constexpr uint8_t PIN_BUTTON_1 = 32;  // short press: toggle 12/24 h
constexpr uint8_t PIN_BUTTON_2 = 33;  // short press: OLED wake (later); 5 s hold: WiFi reset (later)

// I2C addresses
constexpr uint8_t ADDR_7SEG = 0x70;
constexpr uint8_t ADDR_RTC = 0x68;
constexpr uint8_t ADDR_VEML7700 = 0x10;
constexpr uint8_t ADDR_OLED = 0x3C;

constexpr uint32_t DISPLAY_TICK_MS = 250;
constexpr uint32_t LUX_TICK_MS = 500;
constexpr uint32_t BUTTON_LONG_PRESS_MS = 5000;
