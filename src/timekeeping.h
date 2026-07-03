#pragma once

#include <Arduino.h>

// DS3231 always stores UTC. Local time/DST is computed at display time via
// the POSIX TZ string (TZ_STRING in config.h).
class Timekeeping {
 public:
  bool begin();  // returns false if RTC not found
  bool rtcPresent() const { return _rtcPresent; }
  bool timeValid() const { return _timeValid; }

  // Set from a UTC epoch (serial command now, NTP later). Writes the RTC and
  // the system clock.
  void setUtcEpoch(time_t epoch);

  // Local wall-clock time for display. Returns false if time isn't valid yet.
  bool localTime(struct tm &out);

 private:
  bool _rtcPresent = false;
  bool _timeValid = false;
};

extern Timekeeping timekeeping;
