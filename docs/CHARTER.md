# Under-TV Clock — Project Charter v0.5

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
| 0.96" SSD1306 OLED, I2C, 128x64 | Hosyond 5-pack (Amazon) | Qty needed: 1; pack gives spares. Bare 4-pin header, not STEMMA QT — soldered onto the I2C bus (see GPIO budget). Dual-color panel: yellow rows 0-15, blue rows 16-63, physical gap at the boundary |
| 7mm momentary pushbutton, prewired, SPST | Gebildet 12-pack (Amazon) | Qty needed: 1; pack gives spares for future projects |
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
- I2C bus (SDA/SCL): 2 pins, shared by all four I2C devices. Topology:
  Feather QT port → 7-seg → VEML7700 via intact QT cables; a third QT cable is
  cut in half, its JST end in the VEML's free port and its wires soldered to
  the RTC pads (red→Vin, black→GND, yellow→SCL, blue→SDA; BAT/32K/SQW/RST
  unconnected). OLED soldered directly to the Feather's 3V/GND/SDA/SCL header
  holes.
- 1x button: GPIO33, `INPUT_PULLUP`, switches to GND — no external resistor.
  GPIO32 reserved if a second button is ever needed; avoid GPIO12 (boot
  strapping pin) and GPIO13 (onboard red LED).
- No SPI wiring needed (OLED is I2C).

## Firmware & Behavior Decisions

- **Framework:** PlatformIO + Arduino core (same toolchain as
  office-co2-monitor). Captive-portal patterns reusable from AirBox.
- **Time storage:** DS3231 always stores UTC. Local time/DST computed at display
  time via POSIX TZ string — no custom transition-date logic. The zone is a
  portal setting (dropdown of US zones + a custom-POSIX field for anything
  else), stored in NVS, defaulting to US Eastern — so a move or a gifted clock
  never needs a recompile.
- **Time source:** NTP resyncs the RTC periodically; RTC covers boot-before-WiFi
  and any outages. NTP results are sanity-checked before they may touch the
  DS3231 (must fall in a mid-2026–2038 window — a corrupted packet, e.g. 1970,
  is rejected and the system clock rolled back to the RTC). The 2038 ceiling
  is the platform's 32-bit time_t limit, not a choice: the whole time stack
  wraps in Jan 2038 regardless. Remedy when it matters: rebuild on a 64-bit
  time_t core (3.x+), raise NTP_SANE_MAX, OTA — the static_assert in config.h
  is the signpost. The RTC is only
  rewritten when NTP disagrees by ≥2 s. SNTP's callback runs on another task,
  so it only queues the result; all validation and RTC I2C happen on the main
  loop task.
- **12/24-hour format:** Stored in NVS (`Preferences` library), survives power
  cycles. Changed via portal settings page / HA — no physical button (usage
  would be near zero; serial `f` command covers the bench meanwhile). No PM
  indicator in 12-hour mode.
- **Display power (decided):** the 7-seg runs on STEMMA QT 3.3V only — no 5V
  V+ jumper. Peak brightness is lower than spec and that's the point:
  reasonable and understated for the living room.
- **Brightness:** HT16K33's native 16-step register, driven by VEML7700 lux
  reading with hysteresis smoothing to avoid flicker at borderline light levels.
  Curve endpoints (min brightness, and whether to blank the display entirely
  below a lux threshold at night) exposed as MQTT-tunable settings so dark-room
  behavior can be dialed in after the enclosure is built — no reflash needed.
- **Lux calibration:** VEML7700 sits behind a transparent PETG window (see
  Enclosure), which attenuates readings somewhat — apply a scale factor in
  firmware, calibrated once against open-air readings.
- **OTA updates:** ElegantOTA at `/update`, behind the same basic auth as the
  settings page. mDNS makes the device reachable at `simpleclock.local`;
  `scripts/ota.sh` builds and flashes in one command. Verified end-to-end —
  no USB fishing behind the TV.
- **Colon:** Built into the 7-segment display glass — no separate hardware or
  alignment work required. Lit solid whenever time is shown — no blinking
  (distraction in a busy family room). Off in setup mode. NTP-sync health is
  visible in HA diagnostics and on the OLED status screen instead.
- **Diffusion:** Not needed — 7-segment digits are self-diffusing through their
  own plastic segment windows.
- **WiFi setup:** No hardcoded credentials. Boots to AP + captive portal if
  unconfigured. AP creds `SimpleClk` / `clock1234`. Setup screen is TEXT ONLY —
  the QR idea died on hardware: the dual-color OLED's physical yellow/blue gap
  breaks any code spanning it, the blue zone alone is too short for a `WIFI:`
  payload, and OLED PWM flicker fights phone cameras anyway. Layout leans into
  the zones instead: yellow header, size-2 SSID/password in blue, portal IP at
  the bottom. (A single-color OLED would make the QR viable again — the code
  is in git history at v0.2.1 if that swap ever happens.) Config page at
  192.168.4.1: network picker (live scan), password, NTP server, 12/24 h.
  Saving reboots into STA mode. iOS sometimes needs manual "Join without
  Internet" instead of auto-popping the portal.
- **Settings auth:** Exposure is settings-only (no secrets beyond WiFi creds),
  so risk is limited — but lock down the config/OTA endpoints anyway: AP is
  WPA2, and the web UI (portal in STA mode + ElegantOTA page) gets basic auth
  (`admin` / the AP password). AP-mode setup is unauthenticated — you're
  physically present reading the credentials off the clock.
- **Setup-mode display:** While in AP/portal mode the 7-seg shows `CnF`.
  `SEt` was rejected because S and 5 are the same segments; `CnfG` because
  uppercase G reads as a near-6. C, n, and F have no digit lookalikes.
- **OLED behavior:** Default off; auto-timeout back to off after 30–60s of
  inactivity. Button short press wakes it: AP credentials setup screen when
  unconfigured, status screen (SSID, IP, RSSI, last sync, lux/brightness) when
  configured.
- **Button long-press:** Held 5 s = forget WiFi and return to AP setup mode.
  OLED wakes on press; from 3 s it shows a reset warning countdown, and
  releasing early cancels.

## Home Assistant / MQTT Integration

MQTT discovery, entities auto-created on the HA side:

- **Brightness:** manual override control (0–15) plus an auto/manual mode
  switch — auto mode defers to the VEML7700-driven curve. Auto-curve tuning
  knobs (min brightness, night-blank lux threshold) exposed as number entities.
- **Display switch:** master on/off for the 7-seg ("movie night") — HA scenes
  and automations drive it. Runtime-only, never persisted: a power blip
  brings the clock back on. Auto-dim keeps running while blanked.
- **NTP sync:** configurable NTP server source (default public pool, with the
  option to point at a different host — useful once the Stratum-1 NTP server
  project is running), a manual "sync now" trigger, and a last-synced-time
  sensor.
- **Diagnostics:** WiFi signal strength (RSSI), uptime, last sync timestamp,
  RTC drift at last sync, ambient lux, current brightness, active timezone
  (EST/EDT — live proof the automatic DST handling works), and an RTC-battery
  binary sensor (ON after any boot where the RTC lost time = dead/missing
  CR1220 during an outage; the DS3231 has no voltage readout, so this flag is
  the honest capability without extra wiring). (Deviation
  from plan: ArduinoHA doesn't support HA's diagnostic entity category, so
  they arrive as regular sensors — hide them from dashboards on the HA side.)
- **Implementation:** ArduinoHA (home-assistant-integration) — streams
  discovery JSON, so no PubSubClient buffer-size trap. Broker host/port/user/
  pass configured on the portal settings page; MQTT fully disabled when no
  host is set. Availability via shared LWT. Night-blank has a +20% unblank
  band so borderline light can't strobe the display.

## Enclosure

- Designed in SolidWorks, printed on the H2D or A1 Mini.
- Layout (as you face the clock): OLED on the left, 7-segment display in the
  middle, VEML7700 on the right (flipped from the original plan after
  test-fitting). Longer enclosure, but gives each element its own zone.
- VEML7700 recessed in an open aperture — the planned PETG window was dropped
  during the build: the bare recess baffles the display/TV light just as well
  with zero attenuation, so the lux scale factor stays at 1.0 (the firmware
  knob remains for future builds). Green power-LED jumper cut (sensor-adjacent
  glow would bias night readings).
- Open cutout for the 7-segment face — no tint or diffuser window.
- OLED cutout on the front; the single button on the rear panel — rarely
  touched after setup. Rear presses push the unit backward, so either grippy
  feet or a recessed/top-edge button pocket so a press doesn't slide the
  clock.

## Maintenance notes

The build phase is complete (v1.0, 2026-07-04); everything below is
care-and-feeding for a deployed appliance.

- **Live tuning:** min brightness, night-blank lux, and lux scale are runtime
  knobs (HA or the settings page) — tune in situ, no reflash.
- **Health:** `simpleclock.local/status` (basic auth) returns JSON: fw,
  uptime, heap, RSSI, MQTT/NTP state, RTC drift, lux, i2c errors. An HA
  automation on device-unavailable >5 min is the recommended tripwire.
- **CR1220:** expect ~a decade of shelf life (it only discharges during
  outages). The HA "RTC battery" sensor trips after any boot where the RTC
  lost time — that's the replacement signal. Enclosure has a service path.
- **Dependencies:** exact-pinned in platformio.ini; re-pin only with a
  reason and a hardware reverify. CI compiles every push.
- **2038:** 32-bit time_t wraps in Jan 2038; remedy is a rebuild on a 64-bit
  time_t core (3.x+), raise NTP_SANE_MAX, OTA. static_assert in config.h is
  the signpost.
- **Security posture:** compiled shared password (AP/web/OTA) is an accepted
  LAN-only trade-off, documented in the README. First thing to revisit if
  the clock ever lives on a less-trusted network.

## Changelog

- **v1.5 (2026-07-09):** fw v1.4.0 "black box": reset reason + NVS boot
  counter (in /status, boot log, event log); RAM ring event log (48 entries:
  boots, WiFi/MQTT transitions, NTP anomalies, OTA, settings changes) at
  auth'd /log + serial 'l'; 30 s task watchdog (hung loop → auto-reboot with
  named reason, RTC restores time in seconds); HA Restart button; HA "Clock
  time" timestamp sensor — the displayed time itself, so HA can audit the
  clock's actual job (drift-vs-now alert automation now possible).
- **v1.4 (2026-07-09):** fw v1.3.0: live clock on the settings page (big red
  digits under the title, ticks client-side, resyncs from the device every
  minute, honors 12/24 h — it IS a clock, after all). /status gains
  local_time. NTP watchdog added after burn-in observation of a 2.7 h-stale
  sync: if SNTP goes quiet >2 h while WiFi is up, re-kick it (15 min
  backoff). Burn-in verdict: 4.2 days, heap flat, drift +1 s, 0 i2c errors.
- **v1.3 (2026-07-05):** fw v1.2.0: "Brightness boost" knob (-5..+5, HA number
  + portal field, NVS) — flat output-side shift on the auto-dim curve to
  compensate the new tinted acrylic cover panel without corrupting lux
  readings or night-blank semantics. Panel ordered from SendCutSend: Dark
  Gray 7074 (light gray as backup), 5.5×2.75", 0.118", bolt pattern 5.0×2.25,
  0.135" clearance holes for M3×5 into printed bosses, 0.2" corner radius.
- **v1.2 (2026-07-05):** Codex re-audit triage, fw v1.1.1: invalid custom TZ
  now preserves the previous zone instead of resetting to Eastern; /status
  gains night_blank and its AP-mode auth comment matches behavior; lux-scale
  bounds unified at 0.1–5 everywhere; settings-page CSS facelift (dark-mode
  aware, dependency-free); README de-versioned to v1.x; Open Items replaced
  by Maintenance notes. Security posture unchanged per owner decision.
- **v1.1 (2026-07-05):** fw v1.1.0 (flash AFTER burn-in): settings page
  reaches parity with HA — sectioned Clock / WiFi / Home Assistant layout,
  adds min-brightness, night-blank lux, and lux-scale fields, plus a live
  status header. Clock-section saves apply immediately without reboot (and
  republish to HA so the entities stay in sync); only WiFi/MQTT changes
  reboot. New auth'd /status JSON endpoint for remote health checks.
- **v1.0 (2026-07-04):** COMPLETE. Enclosure built and clock deployed under
  the TV; VEML7700 recessed in an open aperture (PETG window dropped — better
  optics, zero attenuation, lux scale stays 1.0). Firmware tagged v1.0.0 for
  the 72-hour burn-in. Remaining knobs (night-blank threshold, min
  brightness) are runtime HA settings, tuned in place.
- **v0.13 (2026-07-04):** External audit (Codex) triage, fw v0.4.3: lux scale
  factor implemented (the long-promised PETG-window calibration, HA number
  0.1–5×, applied at read so all lux consumers see room-true values); library
  versions pinned exactly; GitHub Actions CI compile check; portal input
  clamps (SSID/password/host lengths, port 1–65535, POSIX-TZ sniff test);
  charter's stale "2046" NTP window corrected to the platform-truth 2038.
  Declined with rationale: secrets extraction (accepted-risk stands), SNTP
  handoff mutex (volatile pair is sound on this platform; worst case is a
  benign double-process), OTA button-gating (friction outweighs risk on a
  trusted LAN).
- **v0.12 (2026-07-04):** fw v0.4.2: HA Display switch (movie-night blanking,
  runtime-only). Fixed Timezone sensor stuck at "unknown": sensor states
  aren't broker-retained, so change-only publishing strands entities — all
  sensors now publish every cycle and immediately on connect; zone comes from
  persistent tzname instead of strftime; last-sync payload moved to a static
  buffer (ArduinoHA keeps the pointer).
- **v0.11 (2026-07-03):** fw v0.4.1: timezone is now a portal setting (US
  zone dropdown + custom POSIX field, NVS-stored, default Eastern) — the last
  compile-time-only setting eliminated; clock is now fully move/gift-ready.
- **v0.10 (2026-07-03):** fw v0.4.0 (pending flash — clock is off power for
  enclosure work): timezone sensor in HA + zone abbreviation on the OLED NTP
  line (visible DST confirmation), RTC-battery binary sensor from the DS3231
  stopped-oscillator flag. BAT-pin ADC voltage monitoring considered and
  rejected: the sense wire would drain the coin cell through the unpowered
  ESP32's protection diodes whenever the clock is unplugged.
- **v0.9 (2026-07-03):** Enclosure phase kickoff. Display power decided: QT
  3.3V only, no 5V jumper (understated brightness preferred). VEML7700 power
  LED jumper to be cut (sensor-adjacent glow). docs/DIMENSIONS.md added as
  the SolidWorks cross-check sheet.
- **v0.8 (2026-07-03):** Post-completion audit + hardening pass (fw v0.3.7,
  OTA-delivered, fixes verified live): HTML-escaping of all portal echoes
  (incl. scanned SSIDs), CSRF origin check on /save, NVS write-on-change
  guards for the MQTT-exposed settings, mDNS re-announce on WiFi reconnect,
  night-blank knob ceiling raised to 100 lx, docs/naming cleanup
  (factoryReset → wifiReset; boot banner now "Simple Clock").
- **v0.7 (2026-07-03):** MQTT/HA discovery implemented (fw v0.3.0, delivered
  via OTA). Controls: brightness override, auto/manual, 24-h format, sync-now,
  min-brightness, night-blank lux. Sensors: RSSI, lux, brightness, uptime,
  last sync, RTC drift. Night-blank display-off implemented in the dimming
  engine. OTA (v0.2.5) + mDNS simpleclock.local + scripts/ota.sh live.
- **v0.6 (2026-07-03):** QR setup dropped after hardware test — the Hosyond
  OLED turned out to be the dual-color (yellow/blue) variant whose physical
  zone gap breaks a spanning QR. Setup screen is now text-only, zone-aware.
- **v0.5 (2026-07-03):** WiFi layer implemented (fw v0.2.x). Setup word is
  `CnF`, not `SEt` (S≡5 on 7-seg). AP creds SimpleClk/clock1234, QR bumped to
  version 3, portal with network scan + NTP server + 12/24 h fields. NTP
  sanity window (2026–2046) guards the DS3231; RTC rewritten only on ≥2 s
  drift; sync validated on the main task to avoid cross-task I2C. OLED title
  is "Simple Clock - vX.Y.Z".
- **v0.4 (2026-07-03):** Dropped to a single button (GPIO33) — 12/24 h format
  moves to portal settings/HA; GPIO32 reserved. Final wiring topology decided:
  QT chain Feather → 7-seg → VEML, cut QT cable from VEML's free port to RTC
  pads, OLED and button direct-soldered to Feather headers.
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
