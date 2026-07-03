# Under-TV Clock

Replacement for the clock lost when the cable box was removed. ESP32 Feather V2
driving a 1.2" red 7-segment display, with DS3231/NTP timekeeping, VEML7700
auto-dimming, captive-portal WiFi setup, and Home Assistant integration over
MQTT.

See [docs/CHARTER.md](docs/CHARTER.md) for the full project charter (BOM,
firmware decisions, HA entity plan, open items).

## Status

Firmware v0.1.4 — clock core running on breadboard hardware: 7-seg time
display from RTC (UTC + POSIX TZ), VEML7700 auto-dim, 12/24 h button toggle
persisted to NVS. Bench serial commands: `T<epoch>` set time, `b<0-15>`/`a`
manual/auto brightness, `s` status, `p` I2C probe. Next: WiFi captive portal,
NTP, OLED setup screen, MQTT/HA, OTA.
