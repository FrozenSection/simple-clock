#include "timekeeping.h"

#include <RTClib.h>
#include <esp_sntp.h>
#include <sys/time.h>

#include "config.h"
#include "eventlog.h"
#include "settings.h"
#include "wifi_portal.h"

Timekeeping timekeeping;

static RTC_DS3231 rtc;

static void sntpSyncCb(struct timeval *tv) {
  timekeeping.queueNtpResult(tv->tv_sec);
}

bool Timekeeping::begin() {
  // setenv copies the string, so the temporary is fine here (unlike the SNTP
  // server name below).
  setenv("TZ", settings.tz().c_str(), 1);
  tzset();

  if (!rtc.begin()) {
    Serial.println("[time] DS3231 not found");
    return false;
  }
  _rtcPresent = true;

  if (rtc.lostPower()) {
    _rtcLostPower = true;
    logEvent("RTC lost power — check CR1220");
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

void Timekeeping::startNtp(const char *server) {
  _ntpServer = server;
  sntp_set_time_sync_notification_cb(sntpSyncCb);
  // lwip SNTP stores the server-name POINTER, not a copy — it must point at
  // our persistent member, never at the caller's (possibly temporary) string.
  configTzTime(settings.tz().c_str(), _ntpServer.c_str());
  Serial.printf("[time] NTP started, server %s\n", _ntpServer.c_str());
}

void Timekeeping::forceSync() {
  if (_ntpServer.length() == 0) return;
  Serial.println("[time] manual sync requested");
  configTzTime(settings.tz().c_str(), _ntpServer.c_str());  // re-init = immediate query
}

void Timekeeping::applyTimeConfig() {
  setenv("TZ", settings.tz().c_str(), 1);
  tzset();
  // If NTP is already running, restart it with the (possibly new) server;
  // otherwise the next WiFi connect picks the new settings up naturally.
  if (_ntpServer.length()) startNtp(settings.ntpServer().c_str());
  Serial.println("[time] TZ/NTP config re-applied");
}

void Timekeeping::queueNtpResult(time_t epoch) {
  _pendingEpoch = epoch;
  _pendingSync = true;
}

void Timekeeping::loop() {
  // NTP watchdog: SNTP is supposed to poll hourly, but a run of transient
  // failures leaves it quietly stale. Re-kick it, with a backoff so a dead
  // NTP server can't make us hammer DNS.
  if (_lastSyncAt && portal.connected()) {
    time_t age = time(nullptr) - _lastSyncAt;
    if (age > NTP_STALE_S && millis() - _lastKickMs >= NTP_KICK_INTERVAL_MS) {
      _lastKickMs = millis();
      logEvent("NTP stale (%ldm) — re-kicked SNTP", (long)(age / 60));
      forceSync();
    }
  }

  if (!_pendingSync) return;
  _pendingSync = false;
  time_t epoch = _pendingEpoch;

  // SNTP has already set the system clock before we get here — validate,
  // and if the result is garbage, roll the system clock back to the RTC.
  if (epoch < NTP_SANE_MIN || epoch > NTP_SANE_MAX) {
    logEvent("REJECTED insane NTP result (epoch %ld)", (long)epoch);
    if (_rtcPresent && _timeValid) {
      DateTime now = rtc.now();
      struct timeval tv = {.tv_sec = (time_t)now.unixtime(), .tv_usec = 0};
      settimeofday(&tv, nullptr);
      Serial.println("[time] system clock restored from RTC");
    }
    return;
  }

  bool firstSync = (_lastSyncAt == 0);
  _timeValid = true;
  _lastSyncAt = epoch;
  if (firstSync) logEvent("first NTP sync of this boot");

  if (_rtcPresent) {
    time_t rtcEpoch = (time_t)rtc.now().unixtime();
    long drift = (long)(epoch - rtcEpoch);
    _lastDrift = drift;
    if (labs(drift) >= 2) {
      rtc.adjust(DateTime((uint32_t)epoch));
      logEvent("NTP sync: RTC adjusted, drift %+lds", drift);
    } else {
      Serial.printf("[time] NTP sync ok, RTC within %+lds — not rewritten\n", drift);
    }
  } else {
    Serial.println("[time] NTP sync ok (no RTC to update)");
  }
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

const char *Timekeeping::tzAbbrev() {
  struct tm lt;
  if (!localTime(lt)) return "";
  return tzname[lt.tm_isdst > 0 ? 1 : 0];
}
