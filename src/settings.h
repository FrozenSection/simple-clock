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

  String tz() const { return _tz; }  // POSIX TZ string
  void setTz(const String &tz);

  String mqttHost() const { return _mqttHost; }
  uint16_t mqttPort() const { return _mqttPort; }
  String mqttUser() const { return _mqttUser; }
  String mqttPass() const { return _mqttPass; }
  bool mqttConfigured() const { return _mqttHost.length() > 0; }
  void setMqtt(const String &host, uint16_t port, const String &user,
               const String &pass);

  uint8_t minBrightness() const { return _minBrightness; }
  void setMinBrightness(uint8_t v);
  float nightBlankLux() const { return _nightBlankLux; }  // 0 = disabled
  void setNightBlankLux(float v);
  // Compensates for the enclosure's PETG window attenuation; calibrate once
  // against open-air readings after final assembly.
  float luxScale() const { return _luxScale; }
  void setLuxScale(float v);
  // Flat output-side shift on the auto-dim curve (-5..+5) — compensates the
  // display sitting behind a tinted panel without corrupting lux readings.
  int8_t brightnessBoost() const { return _brightnessBoost; }
  void setBrightnessBoost(int8_t v);

  uint32_t bumpBootCount();  // call once per boot
  uint32_t bootCount() const { return _bootCount; }

 private:
  Preferences _prefs;
  bool _use24h = false;
  String _wifiSsid;
  String _wifiPass;
  String _ntpServer;
  String _tz;
  String _mqttHost;
  uint16_t _mqttPort = 1883;
  String _mqttUser;
  String _mqttPass;
  uint8_t _minBrightness = 0;
  float _nightBlankLux = 0;
  float _luxScale = 1.0f;
  int8_t _brightnessBoost = 0;
  uint32_t _bootCount = 0;
};

extern Settings settings;
