#pragma once

#include <Preferences.h>

class Settings {
 public:
  void begin();
  bool use24h() const { return _use24h; }
  void setUse24h(bool v);

 private:
  Preferences _prefs;
  bool _use24h = false;
};

extern Settings settings;
