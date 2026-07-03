#pragma once

#include <Preferences.h>

class Settings {
 public:
  void begin();

  bool use24h() const { return _use24h; }
  void setUse24h(bool v);

  String wifiSsid() const { return _wifiSsid; }
  String wifiPass() const { return _wifiPass; }
  bool wifiConfigured() const { return _wifiSsid.length() > 0; }
  void setWifi(const String &ssid, const String &pass);
  void clearWifi();

  String ntpServer() const { return _ntpServer; }
  void setNtpServer(const String &server);

 private:
  Preferences _prefs;
  bool _use24h = false;
  String _wifiSsid;
  String _wifiPass;
  String _ntpServer;
};

extern Settings settings;
