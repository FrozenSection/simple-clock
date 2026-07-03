#include "settings.h"

Settings settings;

void Settings::begin() {
  _prefs.begin("clock");
  _use24h = _prefs.getBool("use24h", false);
}

void Settings::setUse24h(bool v) {
  _use24h = v;
  _prefs.putBool("use24h", v);
}
