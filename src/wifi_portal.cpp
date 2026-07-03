#include "wifi_portal.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <ElegantOTA.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"
#include "settings.h"
#include "timekeeping.h"

WifiPortal portal;

static WebServer server(80);
static DNSServer dns;

static const char PAGE_TEMPLATE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html><head><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Simple Clock</title><style>
body{font-family:sans-serif;max-width:420px;margin:24px auto;padding:0 12px}
label{display:block;margin:14px 0 4px}
input[type=text],input[type=password]{width:100%;padding:8px;box-sizing:border-box}
button{margin-top:18px;padding:10px 22px}
</style></head><body><h2>Simple Clock setup</h2>
<form method="POST" action="/save">
<label>WiFi network</label>
<input type="text" name="ssid" list="nets" value="%SSID%" required>
<datalist id="nets">%OPTS%</datalist>
<label>WiFi password</label>
<input type="password" name="pass" placeholder="(unchanged if blank)">
<label>NTP server</label>
<input type="text" name="ntp" value="%NTP%">
<label><input type="checkbox" name="h24" %H24%> 24-hour display</label>
<h3>MQTT / Home Assistant (optional)</h3>
<label>Broker host</label>
<input type="text" name="mhost" value="%MHOST%" placeholder="homeassistant.local">
<label>Broker port</label>
<input type="text" name="mport" value="%MPORT%">
<label>MQTT username</label>
<input type="text" name="muser" value="%MUSER%">
<label>MQTT password</label>
<input type="password" name="mpass" placeholder="(unchanged if blank)">
<button>Save &amp; reboot</button>
</form>
<p><a href="/update">Firmware update</a></p>
</body></html>)HTML";

void WifiPortal::begin() {
  WiFi.setHostname("simpleclock");
  if (!settings.wifiConfigured()) {
    startAP();
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.begin(settings.wifiSsid().c_str(), settings.wifiPass().c_str());
    _attemptAt = millis();
    Serial.printf("[wifi] connecting to %s\n", settings.wifiSsid().c_str());
  }
  setupRoutes();
  ElegantOTA.begin(&server, PORTAL_USER, AP_PASS);  // /update, basic auth
  server.begin();
}

void WifiPortal::startAP() {
  _apMode = true;
  WiFi.mode(WIFI_AP_STA);  // STA side enables network scan for the form
  WiFi.softAP(AP_SSID, AP_PASS);
  dns.start(53, "*", WiFi.softAPIP());
  Serial.printf("[wifi] AP mode: %s / %s, portal at http://%s\n", AP_SSID,
                AP_PASS, WiFi.softAPIP().toString().c_str());
}

void WifiPortal::setupRoutes() {
  server.on("/", HTTP_GET, [this] { handleRoot(); });
  server.on("/save", HTTP_POST, [this] { handleSave(); });
  // Captive-portal probes from phones/laptops — redirect them to the form.
  const char *probes[] = {"/generate_204", "/gen_204", "/hotspot-detect.html",
                          "/ncsi.txt", "/connecttest.txt", "/fwlink",
                          "/canonical.html", "/success.txt"};
  for (auto p : probes) server.on(p, [this] { handleCaptive(); });
  server.onNotFound([this] { handleCaptive(); });
}

bool WifiPortal::checkAuth() {
  // Physically-present setup via the AP is unauthenticated; on the home
  // network the settings page requires basic auth.
  if (_apMode) return true;
  if (server.authenticate(PORTAL_USER, AP_PASS)) return true;
  server.requestAuthentication();
  return false;
}

void WifiPortal::handleRoot() {
  if (!checkAuth()) return;

  String opts;
  if (_apMode) {
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n && i < 20; i++) {
      opts += "<option value=\"" + WiFi.SSID(i) + "\">";
    }
    WiFi.scanDelete();
  }

  String page = FPSTR(PAGE_TEMPLATE);
  page.replace("%SSID%", settings.wifiSsid());
  page.replace("%OPTS%", opts);
  page.replace("%NTP%", settings.ntpServer());
  page.replace("%H24%", settings.use24h() ? "checked" : "");
  page.replace("%MHOST%", settings.mqttHost());
  page.replace("%MPORT%", String(settings.mqttPort()));
  page.replace("%MUSER%", settings.mqttUser());
  server.send(200, "text/html; charset=utf-8", page);
}

void WifiPortal::handleSave() {
  if (!checkAuth()) return;
  String ssid = server.arg("ssid");
  if (ssid.length() == 0) {
    server.send(400, "text/plain", "SSID required");
    return;
  }
  // Blank password = keep the stored one (only when the SSID is unchanged —
  // a NEW network with a blank password is genuinely an open network).
  String wpass = server.arg("pass");
  if (wpass.length() == 0 && ssid == settings.wifiSsid()) {
    wpass = settings.wifiPass();
  }
  settings.setWifi(ssid, wpass);
  settings.setNtpServer(server.arg("ntp"));
  settings.setUse24h(server.hasArg("h24"));
  // Blank MQTT password keeps the stored one so editing other fields is safe.
  String mpass = server.arg("mpass");
  if (mpass.length() == 0) mpass = settings.mqttPass();
  settings.setMqtt(server.arg("mhost"), server.arg("mport").toInt(),
                   server.arg("muser"), mpass);
  server.send(200, "text/html; charset=utf-8",
              "<html><body style=\"font-family:sans-serif\"><h2>Saved</h2>"
              "<p>Rebooting — the clock will join <b>" + ssid +
              "</b>.</p></body></html>");
  Serial.printf("[wifi] settings saved (ssid %s), rebooting\n", ssid.c_str());
  delay(800);
  ESP.restart();
}

void WifiPortal::handleCaptive() {
  if (_apMode) {
    server.sendHeader("Location",
                      "http://" + WiFi.softAPIP().toString() + "/", true);
    server.send(302, "text/plain", "");
  } else {
    server.send(404, "text/plain", "not found");
  }
}

void WifiPortal::loop() {
  if (_apMode) dns.processNextRequest();
  server.handleClient();
  ElegantOTA.loop();  // finalize + reboot after an upload

  if (_apMode) return;

  bool up = WiFi.status() == WL_CONNECTED;
  if (up && !_connected) {
    _connected = true;
    Serial.printf("[wifi] connected, IP %s, RSSI %d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    static bool mdnsStarted = false;
    if (!mdnsStarted && MDNS.begin("simpleclock")) {
      mdnsStarted = true;
      MDNS.addService("http", "tcp", 80);
      Serial.println("[wifi] mDNS up: http://simpleclock.local");
    }
    if (!_ntpStarted) {
      _ntpStarted = true;
      timekeeping.startNtp(settings.ntpServer().c_str());
    }
  } else if (!up && _connected) {
    _connected = false;
    _attemptAt = millis();
    Serial.println("[wifi] connection lost");
  } else if (!up && millis() - _attemptAt >= WIFI_RETRY_MS) {
    _attemptAt = millis();
    Serial.println("[wifi] retrying connection");
    WiFi.disconnect();
    WiFi.begin(settings.wifiSsid().c_str(), settings.wifiPass().c_str());
  }
}

String WifiPortal::ipString() const {
  return _apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
}

int WifiPortal::rssi() const { return _connected ? WiFi.RSSI() : 0; }

void WifiPortal::factoryReset() {
  Serial.println("[wifi] factory reset — clearing WiFi settings");
  settings.clearWifi();
  delay(100);
  ESP.restart();
}
