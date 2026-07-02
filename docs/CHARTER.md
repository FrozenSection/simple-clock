# Under-TV Clock — Project Charter v0.1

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
| 0.96" SSD1306 OLED, I2C, 128x64 | Hosyond 5-pack (Amazon) | Qty needed: 1; pack gives spares |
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
- I2C bus (SDA/SCL): 2 pins, shared by all four I2C devices above
- 2x buttons: 2 pins, assigned to Feather's input-only analog pins (A2/A3) — these lack internal pull resistors, so each button needs an external pull-up or pull-down resistor
- No SPI wiring needed (OLED is I2C)

## Firmware & Behavior Decisions

- **Time storage:** DS3231 always stores UTC. Local time/DST computed at display
  time via POSIX TZ string (`EST5EDT,M3.2.0,M11.1.0`) — no custom transition-date
  logic, survives DST rule changes as a one-string edit.
- **Time source:** NTP resyncs the RTC periodically; RTC covers boot-before-WiFi
  and any outages.
- **12/24-hour format:** Stored in NVS (`Preferences` library), survives power
  cycles. Toggled by button 1.
- **Brightness:** HT16K33's native 16-step register, driven by VEML7700 lux
  reading with hysteresis smoothing to avoid flicker at borderline light levels.
- **Colon:** Built into the 7-segment display glass — no separate hardware or
  alignment work required.
- **Diffusion:** Not needed — 7-segment digits are self-diffusing through their
  own plastic segment windows.
- **WiFi setup:** No hardcoded credentials. Boots to AP + captive portal if
  unconfigured. OLED displays a WiFi-join QR code (`WIFI:T:WPA;S:<SSID>;P:<password>;;`)
  plus the portal IP as fallback text (iOS sometimes needs manual "Join without
  Internet" instead of auto-popping the portal).
- **OLED behavior:** Default off. Button 2 wakes it to show the AP/QR screen;
  auto-timeout back to off after 30–60s of inactivity. Reserved for future use
  otherwise (status/diagnostics screen TBD).

## Home Assistant / MQTT Integration

MQTT discovery, entities auto-created on the HA side:

- **Brightness:** manual override control (0–15) plus an auto/manual mode
  switch — auto mode defers to the VEML7700-driven curve.
- **NTP sync:** configurable NTP server source (default public pool, with the
  option to point at a different host — useful once the Stratum-1 NTP server
  project is running), a manual "sync now" trigger, and a last-synced-time
  sensor.
- **Diagnostics:** WiFi signal strength (RSSI), uptime, last sync status, and
  current ambient lux reading. Tagged as diagnostic-category entities in HA so
  they don't clutter the main dashboard.

## Enclosure

- Designed in SolidWorks, printed on the H2D or A1 Mini.
- Open cutout for the 7-segment face — no tint or diffuser window.
- Separate cutouts for OLED and both buttons — physical layout not yet
  finalized.

## Open Items

- OLED/button physical layout within the enclosure
- QR code size/scannability on a 128x64 display — the usable QR area is
  roughly 64x64px, which may be tight for reliable phone-camera scanning
  depending on WiFi credential length. Worth testing early; keep the fallback
  IP-address text as a backup path regardless.
- Wiring diagram / breadboard validation before final assembly
- Confirm DigiKey stock on the 7-segment display (#1270) at order time
