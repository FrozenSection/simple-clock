#pragma once

#include <Arduino.h>

// RAM ring buffer of notable events (boots, WiFi/MQTT transitions, NTP
// anomalies, OTA, settings changes), served at /log and dumped by serial
// 'l'. Deliberately not persisted: flash wear isn't worth it when the
// reset reason (which survives reboots in hardware) is the post-crash fact
// that matters. Capacity ~2 days of normal chatter.
constexpr uint8_t EVLOG_SIZE = 48;

// printf-style; also echoes to serial with an [ev] prefix.
void logEvent(const char *fmt, ...);

// Full log, oldest first, one line per event, timestamped with local time
// (or boot-relative seconds before time is valid).
String eventLogText();

// Human-readable cause of the last reboot, from the hardware.
const char *resetReasonName();
