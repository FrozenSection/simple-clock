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
  _tz = _prefs.isKey("tz") ? _prefs.getString("tz") : DEFAULT_TZ;
  _mqttHost = _prefs.isKey("mhost") ? _prefs.getString("mhost") : "";
  _mqttPort = _prefs.getUShort("mport", 1883);
  _mqttUser = _prefs.isKey("muser") ? _prefs.getString("muser") : "";
  _mqttPass = _prefs.isKey("mpass") ? _prefs.getString("mpass") : "";
  _minBrightness = _prefs.getUChar("minbri", 0);
  // floats live in NVS as blobs; getFloat on a missing key logs an error
  _nightBlankLux = _prefs.isKey("nightlux") ? _prefs.getFloat("nightlux") : 0;
  _luxScale = _prefs.isKey("luxscale") ? _prefs.getFloat("luxscale") : 1.0f;
  _brightnessBoost = _prefs.getChar("boost", 0);
}

uint32_t Settings::bumpBootCount() {
  _bootCount = _prefs.getUInt("boots", 0) + 1;
  _prefs.putUInt("boots", _bootCount);
  return _bootCount;
}

void Settings::setBrightnessBoost(int8_t v) {
  v = constrain(v, (int8_t)-5, (int8_t)5);
  if (v == _brightnessBoost) return;
  _brightnessBoost = v;
  _prefs.putChar("boost", v);
}

void Settings::setLuxScale(float v) {
  v = constrain(v, 0.1f, 5.0f);  // matches the portal/HA UI bounds
  if (v == _luxScale) return;
  _luxScale = v;
  _prefs.putFloat("luxscale", _luxScale);
}

void Settings::setMqtt(const String &host, uint16_t port, const String &user,
                       const String &pass) {
  uint16_t p = port ? port : 1883;
  if (host == _mqttHost && p == _mqttPort && user == _mqttUser &&
      pass == _mqttPass) {
    return;
  }
  _mqttHost = host;
  _mqttPort = p;
  _mqttUser = user;
  _mqttPass = pass;
  _prefs.putString("mhost", _mqttHost);
  _prefs.putUShort("mport", _mqttPort);
  _prefs.putString("muser", _mqttUser);
  _prefs.putString("mpass", _mqttPass);
}

void Settings::setMinBrightness(uint8_t v) {
  v = min(v, (uint8_t)15);
  if (v == _minBrightness) return;
  _minBrightness = v;
  _prefs.putUChar("minbri", _minBrightness);
}

void Settings::setNightBlankLux(float v) {
  v = max(v, 0.0f);
  if (v == _nightBlankLux) return;
  _nightBlankLux = v;
  _prefs.putFloat("nightlux", _nightBlankLux);
}

// All setters skip the NVS write when nothing changed — HA automations can
// hammer the MQTT-exposed settings, and flash cycles are finite.
void Settings::setUse24h(bool v) {
  if (v == _use24h) return;
  _use24h = v;
  _prefs.putBool("use24h", v);
}

void Settings::setWifi(const String &ssid, const String &pass) {
  if (ssid == _wifiSsid && pass == _wifiPass) return;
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

void Settings::setTz(const String &tz) {
  String v = tz.length() ? tz : DEFAULT_TZ;
  if (v == _tz) return;
  _tz = v;
  _prefs.putString("tz", _tz);
}

void Settings::setNtpServer(const String &server) {
  String v = server.length() ? server : DEFAULT_NTP_SERVER;
  if (v == _ntpServer) return;
  _ntpServer = v;
  _prefs.putString("ntp", _ntpServer);
}
