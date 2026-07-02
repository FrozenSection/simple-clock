# Under-TV Clock — Project Charter v0.3

## Overview

Replacement for the clock lost when the cable box was removed. ESP32-based,
larger than the original cable-box display, auto-dimming via ambient light,
NTP/RTC-backed timekeeping, and Home Assistant integration over MQTT. No
hardcoded WiFi credentials — configured via an onboard AP + captive portal.

## Bill of Materials

### Core electronics
| Part | Source | Notes |
|---|---|---|
| ESP32 Feather V2, STEMMA QT | Adafruit #5400 or #5900 | Either works — no stacking headers needed |
| 1.2" 4-Digit 7-Segment Display w/I2C Backpack, Red, STEMMA QT | Adafruit #1270 (via DigiKey — confirm stock) | Colon built into the display glass; ~5 min soldering to attach digit module to backpack |
| DS3231 Precision RTC – STEMMA QT | Adafruit #5188 | Requires CR1220 coin cell (not included) |
| VEML7700 ambient light sensor, STEMMA QT | Adafruit #4162 | Drives auto-dim |
| 0.96" SSD1306 OLED, I2C, 128x64 | Hosyond 5-pack (Amazon) | Qty needed: 1; pack gives spares. Bare 4-pin header, not STEMMA QT — soldered onto the I2C bus (see GPIO budget) |
| 7mm momentary pushbutton, prewired, SPST | Gebildet 12-pack (Amazon) | Qty needed: 2; pack gives spares for future projects |
| STEMMA QT cables | Qty 3 | Feather → 7-seg → RTC → VEML7700 chain |
| CR1220 coin cell | — | For DS3231 backup |
| USB-C cable + 5V USB adapter | — | Standard power, no special supply needed |

### I2C address map (for reference)
| Device | Address |
|---|---|
| VEML7700 | 0x10 |
| DS3231 | 0x68 |
| SSD1306 OLED | 0x3C (typical default — confirm against module) |
| 7-segment backpack | 0x70 (jumper-adjustable 0x70–0x77) |

### GPIO budget
- I2C bus (SDA/SCL): 2 pins, shared by all four I2C devices. STEMMA QT chain
  covers the 7-seg, RTC, and VEML7700; the OLED is soldered directly to the
  Feather's SDA/SCL pads (no adapter cable for this build).
- 2x buttons: 2 ordinary GPIOs (GPIO32 and GPIO33), `INPUT_PULLUP`, buttons
  switch to GND — no external resistors. Avoid GPIO12 (boot strapping pin) and
  GPIO13 (onboard red LED).
- No SPI wiring needed (OLED is I2C).

## Firmware & Behavior Decisions

- **Framework:** PlatformIO + Arduino core (same toolchain as
  office-co2-monitor). Captive-portal patterns reusable from AirBox.
- **Time storage:** DS3231 always stores UTC. Local time/DST computed at display
  time via POSIX TZ string (`EST5EDT,M3.2.0,M11.1.0`) — no custom transition-date
  logic, survives DST rule changes as a one-string edit.
- **Time source:** NTP resyncs the RTC periodically; RTC covers boot-before-WiFi
  and any outages.
- **12/24-hour format:** Stored in NVS (`Preferences` library), survives power
  cycles. Toggled by button 1. No PM indicator in 12-hour mode.
- **Brightness:** HT16K33's native 16-step register, driven by VEML7700 lux
  reading with hysteresis smoothing to avoid flicker at borderline light levels.
  Curve endpoints (min brightness, and whether to blank the display entirely
  below a lux threshold at night) exposed as MQTT-tunable settings so dark-room
  behavior can be dialed in after the enclosure is built — no reflash needed.
- **Lux calibration:** VEML7700 sits behind a transparent PETG window (see
  Enclosure), which attenuates readings somewhat — apply a scale factor in
  firmware, calibrated once against open-air readings.
- **OTA updates:** ElegantOTA. Device lives behind/under the TV; no USB fishing
  for firmware tweaks.
- **Colon:** Built into the 7-segment display glass — no separate hardware or
  alignment work required. Lit solid whenever time is shown — no blinking
  (distraction in a busy family room). Off in setup mode. NTP-sync health is
  visible in HA diagnostics and on the OLED status screen instead.
- **Diffusion:** Not needed — 7-segment digits are self-diffusing through their
  own plastic segment windows.
- **WiFi setup:** No hardcoded credentials. Boots to AP + captive portal if
  unconfigured. AP SSID/password are firmware-chosen and deliberately short,
  keeping the WiFi-join QR (`WIFI:T:WPA;S:<SSID>;P:<password>;;`) at QR
  version 2 (25×25 modules) — renders at 2px/module on the OLED with a quiet
  zone, comfortably scannable. OLED also shows the portal IP as fallback text
  (iOS sometimes needs manual "Join without Internet" instead of auto-popping
  the portal).
- **Settings auth:** Exposure is settings-only (no secrets beyond WiFi creds),
  so risk is limited — but lock down the config/OTA endpoints anyway: AP is
  WPA2, and the web UI (portal in STA mode + ElegantOTA page) gets basic auth.
- **Setup-mode display:** While in AP/portal mode the 7-seg shows `SEt`
  (S, E, and lowercase t all render cleanly on 7-segment; "setup" doesn't fit
  in 4 digits). Fall back to dashes if it proves illegible on real glass.
- **OLED behavior:** Default off; auto-timeout back to off after 30–60s of
  inactivity. Button 2 short press wakes it: QR/AP setup screen when
  unconfigured, status screen (SSID, IP, RSSI, last sync, lux/brightness) when
  configured.
- **Button long-press:** Button 2 held 5 s = forget WiFi and return to AP setup
  mode. OLED wakes on press; from 3 s it shows a reset warning countdown, and
  releasing early cancels. Button 1 long-press unassigned for now.

## Home Assistant / MQTT Integration

MQTT discovery, entities auto-created on the HA side:

- **Brightness:** manual override control (0–15) plus an auto/manual mode
  switch — auto mode defers to the VEML7700-driven curve. Auto-curve tuning
  knobs (min brightness, night-blank lux threshold) exposed as number entities.
- **NTP sync:** configurable NTP server source (default public pool, with the
  option to point at a different host — useful once the Stratum-1 NTP server
  project is running), a manual "sync now" trigger, and a last-synced-time
  sensor.
- **Diagnostics:** WiFi signal strength (RSSI), uptime, last sync status, and
  current ambient lux reading. Tagged as diagnostic-category entities in HA so
  they don't clutter the main dashboard.

## Enclosure

- Designed in SolidWorks, printed on the H2D or A1 Mini.
- Layout (as you face the clock): VEML7700 on the left, 7-segment display in
  the middle, OLED on the right. Longer enclosure, but gives each element its
  own zone.
- VEML7700 recessed behind a transparent PETG window, positioned so it reads
  room light without line-of-sight to the red digits (avoids an auto-dim
  feedback loop; firmware hysteresis is the backstop, placement is the fix).
- Open cutout for the 7-segment face — no tint or diffuser window.
- OLED cutout on the front; both buttons on the rear panel — rarely touched
  after setup. Rear presses push the unit backward, so either grippy feet or a
  recessed/top-edge button pocket so a press doesn't slide the clock.

## Open Items

- Enclosure detail design: exact side-by-side dimensions, rear button
  placement/recess, VEML7700 recess/baffle geometry
- Night behavior tuning (min brightness vs. full blank below threshold) — do
  after enclosure is built and sensor is in final position, via the MQTT knobs
- Quick QR scannability sanity check on real hardware (low risk now that AP
  creds are firmware-chosen and short; IP fallback text stays regardless)
- Breadboard check: the 1.2" backpack's LED supply (V+) wants 5V for full
  brightness — STEMMA QT carries 3.3V only. If digits are dim on QT power
  alone, jumper V+ to the Feather's USB (5V) pin
- Wiring diagram / breadboard validation before final assembly
- Confirm DigiKey stock on the 7-segment display (#1270) at order time

## Changelog

- **v0.3 (2026-07-02):** UI decisions: colon solid, never blinks; no PM dot in
  12-hour mode; button 2 5-second long-press = WiFi reset with OLED warning
  countdown from 3 s; 7-seg shows `SEt` in setup mode; OLED short-press shows a
  status screen once configured (QR screen only when unconfigured). Enclosure:
  lux left / OLED right as faced; buttons moved to the rear panel.
- **v0.2 (2026-07-02):** Buttons moved from input-only A2/A3 to GPIO32/33 with
  internal pull-ups (no external resistors). OLED bus connection decided:
  soldered, no adapter cable. AP credentials firmware-chosen/short to bound QR
  size; basic auth on config/OTA endpoints. Enclosure layout: lux | 7-seg |
  OLED, VEML7700 recessed behind clear PETG window with firmware lux scale
  factor. Night-dimming behavior made MQTT-tunable, tuning deferred until
  enclosure exists. OTA via ElegantOTA. Framework: PlatformIO + Arduino.
- **v0.1:** Initial charter.
