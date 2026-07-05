#pragma once

#include <Arduino.h>

// WiFi lifecycle + captive portal. No stored credentials → AP mode with a
// captive config page (http://192.168.4.1). Stored credentials → STA with
// periodic retry; the settings page stays available behind basic auth.
// WiFi reset (button long-press) clears credentials and reboots into AP.
class WifiPortal {
 public:
  void begin();
  void loop();

  bool apMode() const { return _apMode; }
  bool connected() const { return _connected; }
  String ipString() const;
  int rssi() const;

  void wifiReset();  // clear WiFi creds only + reboot into AP mode

 private:
  void startAP();
  void setupRoutes();
  void handleRoot();
  void handleSave();
  void handleStatus();
  void handleCaptive();
  bool checkAuth();

  bool _apMode = false;
  bool _connected = false;
  bool _ntpStarted = false;
  uint32_t _attemptAt = 0;
};

extern WifiPortal portal;
