# Component dimensions — enclosure reference

Cross-check sheet for SolidWorks. Sources: ✅ = Adafruit product listing /
Feather mechanical spec (authoritative), 📏 = typical value or unlisted —
**verify with calipers on the actual part before modeling**.

## ESP32 Feather V2 (Adafruit #5400)

| Item | Value | Source |
|---|---|---|
| PCB | 52.3 × 22.8 mm (with connector overhangs), 7.2 mm tall | ✅ |
| Bare-board Feather spec | 50.8 × 22.86 mm (2.0" × 0.9") | ✅ |
| Mounting holes | 4, one per corner, 2.54 mm (0.1") dia | ✅ |
| Hole centers from edges | ~2.54 mm in from each edge | 📏 confirm |
| USB-C | short edge, centered; cable boot needs ~10 mm clearance behind panel | 📏 |
| STEMMA QT jack | short edge opposite USB | 📏 confirm side |
| Weight | 6.0 g | ✅ |

## 1.2" 4-digit 7-seg + backpack, assembled (Adafruit #1270)

| Item | Value | Source |
|---|---|---|
| Assembled module | 120 × 50 × 13 mm (L × W × D) per listing | ✅ ⚠️ *listing value looks generous vs. the part — measure; the display glass itself is smaller than the backpack outline* |
| Digit height | 30.5 mm (1.2") | ✅ (product name) |
| Face cutout | open cutout sized to the *glass* face, not the PCB | design note |
| Mounting holes | none on backpack corners — plan a cradle/shelf or standoff clamps | 📏 confirm |

## DS3231 RTC breakout (#3013-style, Vin/GND/SCL/SDA/BAT/32K/SQW/RST)

| Item | Value | Source |
|---|---|---|
| PCB | 23 × 17.6 mm, 7.2 mm tall incl. battery holder | ✅ |
| CR1220 holder | on the **back** — do not entomb: leave a service path for the coin cell (lasts years, not forever) | ✅ |
| Mounting holes | 2 (check dia — likely 2.5 mm) | 📏 |
| Weight | 2.1 g | ✅ |

## VEML7700 lux sensor (Adafruit #4162)

| Item | Value | Source |
|---|---|---|
| PCB | ~25.4 × 17.8 mm (standard Adafruit 1.0" × 0.7" breakout) | 📏 verify |
| Mounting holes | 2, ~2.5 mm dia | 📏 |
| Sensor element | small clear package near board center-end — the recess centers on the **sensor**, not the PCB (as built: open aperture, no window) | 📏 mark position |
| Power LED | green, adjacent to sensor — **cut the LED jumper on the back** (glows through the window, biases night readings) | build note |

## 0.96" SSD1306 OLED (Hosyond, generic)

Generic module — dimensions vary by batch even within one 5-pack.
**Measure your soldered unit**; typical values to sanity-check against:

| Item | Typical | Note |
|---|---|---|
| PCB | ~27.3 × 27.8 mm | 📏 |
| Mounting holes | 4 × ~3 mm at corners, ~23.5 mm spacing | 📏 |
| Active glass area | ~21.7 × 10.9 mm, offset **below** PCB center | 📏 critical — cutout follows the glass, and remember rows 0–15 are the yellow strip |
| Glass + flex cable | flex folds behind glass at bottom edge — keep cutout clear of it | 📏 |

## Button (Gebildet 7 mm momentary)

| Item | Value | Note |
|---|---|---|
| Panel hole | 7 mm dia | threaded barrel + nut, rear panel |
| Panel thickness | works up to ~4–5 mm typically | 📏 check thread length |
| Behind-panel depth | ~15–20 mm incl. wire exits | 📏 |

## Assembly clearances

- **STEMMA QT cables:** JST-SH plugs exit the board edge — allow ~8–10 mm
  beyond each jack plus bend radius; don't pin a cable against a wall.
- **USB-C power:** cable + boot typically needs 25–30 mm behind the Feather's
  port; plan the rear cable exit accordingly.
- **VEML7700 recess:** right face (as viewed), sensor with no line-of-sight
  to the red digits. As built: open aperture — the planned PETG window was
  dropped, so no lux-scale calibration needed (knob exists for future builds).
- **7-seg brightness:** runs on QT 3.3 V by decision (understated for the
  living room) — no 5 V wire to route.
- **CR1220 access:** RTC battery faces whichever way you mount it — leave a
  removable panel or enough finger/tweezer room.
