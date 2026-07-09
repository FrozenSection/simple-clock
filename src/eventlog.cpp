#include "eventlog.h"

#include <esp_system.h>
#include <stdarg.h>
#include <time.h>

struct Entry {
  time_t at;    // epoch when time was valid at log time, else 0
  uint32_t ms;  // millis() fallback timestamp
  char msg[60];
};

static Entry ring[EVLOG_SIZE];
static uint8_t head = 0;
static uint8_t count = 0;

void logEvent(const char *fmt, ...) {
  Entry &e = ring[head];
  head = (head + 1) % EVLOG_SIZE;
  if (count < EVLOG_SIZE) count++;

  e.ms = millis();
  time_t now = time(nullptr);
  e.at = (now > 1600000000) ? now : 0;

  va_list ap;
  va_start(ap, fmt);
  vsnprintf(e.msg, sizeof(e.msg), fmt, ap);
  va_end(ap);

  Serial.printf("[ev] %s\n", e.msg);
}

String eventLogText() {
  String out;
  out.reserve(count * 84 + 16);
  for (uint8_t i = 0; i < count; i++) {
    const Entry &e = ring[(head + EVLOG_SIZE - count + i) % EVLOG_SIZE];
    char line[96];
    if (e.at) {
      struct tm lt;
      localtime_r(&e.at, &lt);
      snprintf(line, sizeof(line), "%04d-%02d-%02d %02d:%02d:%02d  %s\n",
               lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour,
               lt.tm_min, lt.tm_sec, e.msg);
    } else {
      snprintf(line, sizeof(line), "boot+%-6lus  %s\n",
               (unsigned long)(e.ms / 1000), e.msg);
    }
    out += line;
  }
  if (out.length() == 0) out = "(no events)\n";
  return out;
}

const char *resetReasonName() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_SW: return "software restart";
    case ESP_RST_PANIC: return "panic/crash";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "other watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake";
    case ESP_RST_EXT: return "external reset";
    default: return "unknown";
  }
}
