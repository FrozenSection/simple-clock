#pragma once

#include <Arduino.h>

#define FIRMWARE_VERSION "1.4.0"

// Default POSIX TZ (US Eastern). The active zone is a portal setting stored
// in NVS — this is only the out-of-the-box value.
#define DEFAULT_TZ "EST5EDT,M3.2.0,M11.1.0"

// Setup AP. Short creds keep the WiFi QR small; 9 chars fits the OLED's
// text column next to the QR code.
#define AP_SSID "SimpleClk"
#define AP_PASS "clock1234"
// Basic auth for the settings/OTA pages once on the home network.
#define PORTAL_USER "admin"

#define DEFAULT_NTP_SERVER "pool.ntp.org"
// Sanity window for NTP results before they may touch the DS3231: reject
// anything before this firmware existed or after 2038-01-01. The upper bound
// MUST fit in this core's 32-bit time_t — a larger literal wraps negative and
// rejects every sync (learned the hard way; see v0.3.4).
constexpr time_t NTP_SANE_MIN = 1783000000;
constexpr time_t NTP_SANE_MAX = 2145916800;
static_assert(NTP_SANE_MAX > NTP_SANE_MIN, "NTP sanity window overflowed time_t");

constexpr uint32_t WIFI_RETRY_MS = 30000;

// NTP watchdog: SNTP polls hourly, but transient DNS/pool failures can make
// it go quiet (observed: 2.7h stale during burn-in). Past this staleness,
// re-kick SNTP, at most once per interval.
constexpr time_t NTP_STALE_S = 2 * 3600;
constexpr uint32_t NTP_KICK_INTERVAL_MS = 15 * 60 * 1000;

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
