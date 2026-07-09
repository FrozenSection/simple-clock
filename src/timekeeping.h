#pragma once

#include <Arduino.h>

// DS3231 always stores UTC. Local time/DST is computed at display time via
// the POSIX TZ string (TZ_STRING in config.h). NTP resyncs the RTC, but only
// after a sanity check — a corrupted NTP result (1970, rollover garbage)
// must never overwrite a healthy RTC. The SNTP callback fires on a different
// FreeRTOS task, so it only queues the result; loop() validates it and does
// all RTC I2C from the main task.
class Timekeeping {
 public:
  bool begin();  // returns false if RTC not found
  void loop();
  bool rtcPresent() const { return _rtcPresent; }
  bool timeValid() const { return _timeValid; }
  // True if the RTC reported stopped-oscillator at boot: either a first-ever
  // power-up or a dead/missing CR1220 during an outage. Surfaced in HA as a
  // battery-problem indicator; latched for this boot.
  bool rtcLostPower() const { return _rtcLostPower; }

  void startNtp(const char *server);
  void forceSync();  // re-kick SNTP (HA "sync now" button); no-op before startNtp
  // Re-apply TZ + NTP server from settings after a live portal edit.
  void applyTimeConfig();
  bool ntpSynced() const { return _lastSyncAt != 0; }
  time_t lastSyncAt() const { return _lastSyncAt; }
  long lastDrift() const { return _lastDrift; }  // RTC vs NTP at last sync, s

  // Set from a UTC epoch (serial command or validated NTP). Writes the RTC
  // and the system clock.
  void setUtcEpoch(time_t epoch);

  // Local wall-clock time for display. Returns false if time isn't valid yet.
  bool localTime(struct tm &out);

  // Active zone abbreviation ("EST"/"EDT"), from tzset's persistent tzname —
  // no strftime, no buffer lifetime issues. Empty until time is valid.
  const char *tzAbbrev();

  // Called from the SNTP task callback — queue only, no I2C.
  void queueNtpResult(time_t epoch);

 private:
  bool _rtcPresent = false;
  bool _timeValid = false;
  bool _rtcLostPower = false;
  time_t _lastSyncAt = 0;
  long _lastDrift = 0;
  uint32_t _lastKickMs = 0;
  String _ntpServer;
  volatile bool _pendingSync = false;
  volatile time_t _pendingEpoch = 0;
};

extern Timekeeping timekeeping;
