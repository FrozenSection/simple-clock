#include "settings.h"

#include "config.h"

Settings settings;

void Settings::begin() {
  _prefs.begin("clock");
  _use24h = _prefs.getBool("use24h", false);
  // isKey guards: getString on a missing key logs a scary NVS error.
  _wifiSsid = _prefs.isKey("wssid") ? _prefs.getString("wssid") : "";
  _wifiPass = _prefs.isKey("wpass") ? _prefs.getString("wpass") : "";
  _ntpServer = _prefs.isKey("ntp") ? _prefs.getString("ntp") : DEFAULT_NTP_SERVER;
}

void Settings::setUse24h(bool v) {
  _use24h = v;
  _prefs.putBool("use24h", v);
}

void Settings::setWifi(const String &ssid, const String &pass) {
  _wifiSsid = ssid;
  _wifiPass = pass;
  _prefs.putString("wssid", ssid);
  _prefs.putString("wpass", pass);
}

void Settings::clearWifi() {
  _wifiSsid = "";
  _wifiPass = "";
  _prefs.remove("wssid");
  _prefs.remove("wpass");
}

void Settings::setNtpServer(const String &server) {
  _ntpServer = server.length() ? server : DEFAULT_NTP_SERVER;
  _prefs.putString("ntp", _ntpServer);
}
