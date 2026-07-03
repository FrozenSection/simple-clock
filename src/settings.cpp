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
  _mqttHost = _prefs.isKey("mhost") ? _prefs.getString("mhost") : "";
  _mqttPort = _prefs.getUShort("mport", 1883);
  _mqttUser = _prefs.isKey("muser") ? _prefs.getString("muser") : "";
  _mqttPass = _prefs.isKey("mpass") ? _prefs.getString("mpass") : "";
  _minBrightness = _prefs.getUChar("minbri", 0);
  // floats live in NVS as blobs; getFloat on a missing key logs an error
  _nightBlankLux = _prefs.isKey("nightlux") ? _prefs.getFloat("nightlux") : 0;
}

void Settings::setMqtt(const String &host, uint16_t port, const String &user,
                       const String &pass) {
  _mqttHost = host;
  _mqttPort = port ? port : 1883;
  _mqttUser = user;
  _mqttPass = pass;
  _prefs.putString("mhost", _mqttHost);
  _prefs.putUShort("mport", _mqttPort);
  _prefs.putString("muser", _mqttUser);
  _prefs.putString("mpass", _mqttPass);
}

void Settings::setMinBrightness(uint8_t v) {
  _minBrightness = min(v, (uint8_t)15);
  _prefs.putUChar("minbri", _minBrightness);
}

void Settings::setNightBlankLux(float v) {
  _nightBlankLux = max(v, 0.0f);
  _prefs.putFloat("nightlux", _nightBlankLux);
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
