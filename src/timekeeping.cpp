#include "timekeeping.h"

#include <RTClib.h>
#include <sys/time.h>

#include "config.h"

Timekeeping timekeeping;

static RTC_DS3231 rtc;

bool Timekeeping::begin() {
  setenv("TZ", TZ_STRING, 1);
  tzset();

  if (!rtc.begin()) {
    Serial.println("[time] DS3231 not found");
    return false;
  }
  _rtcPresent = true;

  if (rtc.lostPower()) {
    Serial.println("[time] DS3231 lost power — time invalid until set");
    return true;
  }

  // Seed the system clock from the RTC (RTC holds UTC).
  DateTime now = rtc.now();
  struct timeval tv = {.tv_sec = (time_t)now.unixtime(), .tv_usec = 0};
  settimeofday(&tv, nullptr);
  _timeValid = true;
  Serial.printf("[time] system clock seeded from RTC, UTC epoch %lu\n",
                (unsigned long)now.unixtime());
  return true;
}

void Timekeeping::setUtcEpoch(time_t epoch) {
  if (_rtcPresent) {
    rtc.adjust(DateTime((uint32_t)epoch));
  }
  struct timeval tv = {.tv_sec = epoch, .tv_usec = 0};
  settimeofday(&tv, nullptr);
  _timeValid = true;
  Serial.printf("[time] set to UTC epoch %lu\n", (unsigned long)epoch);
}

bool Timekeeping::localTime(struct tm &out) {
  if (!_timeValid) return false;
  time_t now = time(nullptr);
  localtime_r(&now, &out);
  return true;
}
