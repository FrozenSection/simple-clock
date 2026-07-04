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

// Common zones for the portal dropdown; anything else goes in the custom
// POSIX field. DST rules ride along in the string itself.
struct TzOption {
  const char *name;
  const char *posix;
};
static const TzOption TZ_OPTIONS[] = {
    {"US Eastern", "EST5EDT,M3.2.0,M11.1.0"},
    {"US Central", "CST6CDT,M3.2.0,M11.1.0"},
    {"US Mountain", "MST7MDT,M3.2.0,M11.1.0"},
    {"Arizona (no DST)", "MST7"},
    {"US Pacific", "PST8PDT,M3.2.0,M11.1.0"},
    {"Alaska", "AKST9AKDT,M3.2.0,M11.1.0"},
    {"Hawaii (no DST)", "HST10"},
};

static const char PAGE_TEMPLATE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html><head><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Simple Clock</title><style>
body{font-family:sans-serif;max-width:420px;margin:24px auto;padding:0 12px}
label{display:block;margin:14px 0 4px}
input[type=text],input[type=password],select{width:100%;padding:8px;box-sizing:border-box}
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
<label>Timezone</label>
<select name="tz">%TZOPTS%</select>
<label>Custom POSIX TZ (advanced — overrides the selection if filled)</label>
<input type="text" name="tzc" value="%TZC%" placeholder="EST5EDT,M3.2.0,M11.1.0">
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

// Everything echoed into the page — SSIDs (including neighbors' from the
// scan), stored hosts/usernames — gets escaped. An SSID is attacker-supplied
// input as far as this HTML is concerned.
static String htmlEscape(const String &in) {
  String out;
  out.reserve(in.length());
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out += c;
    }
  }
  return out;
}

// CSRF guard for /save: browsers attach an Origin header to cross-site
// POSTs, and cached basic-auth credentials would otherwise ride along with
// a forged request. Requests without Origin (curl, scripts) pass.
static bool originOk() {
  String origin = server.header("Origin");
  if (origin.length() == 0) return true;
  int p = origin.indexOf("://");
  String host = (p >= 0) ? origin.substring(p + 3) : origin;
  int cut = host.indexOf(':');
  if (cut >= 0) host = host.substring(0, cut);
  cut = host.indexOf('/');
  if (cut >= 0) host = host.substring(0, cut);
  host.toLowerCase();
  return host == "simpleclock.local" || host == "simpleclock" ||
         host == WiFi.localIP().toString() ||
         host == WiFi.softAPIP().toString();
}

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
  static const char *headers[] = {"Origin"};
  server.collectHeaders(headers, 1);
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
      opts += "<option value=\"" + htmlEscape(WiFi.SSID(i)) + "\">";
    }
    WiFi.scanDelete();
  }

  String tzOpts;
  bool tzMatched = false;
  for (auto &z : TZ_OPTIONS) {
    bool sel = settings.tz() == z.posix;
    tzMatched |= sel;
    tzOpts += String("<option value=\"") + z.posix + "\"" +
              (sel ? " selected" : "") + ">" + z.name + "</option>";
  }

  String page = FPSTR(PAGE_TEMPLATE);
  page.replace("%SSID%", htmlEscape(settings.wifiSsid()));
  page.replace("%OPTS%", opts);
  page.replace("%NTP%", htmlEscape(settings.ntpServer()));
  page.replace("%TZOPTS%", tzOpts);
  page.replace("%TZC%", tzMatched ? "" : htmlEscape(settings.tz()));
  page.replace("%H24%", settings.use24h() ? "checked" : "");
  page.replace("%MHOST%", htmlEscape(settings.mqttHost()));
  page.replace("%MPORT%", String(settings.mqttPort()));
  page.replace("%MUSER%", htmlEscape(settings.mqttUser()));
  server.send(200, "text/html; charset=utf-8", page);
}

void WifiPortal::handleSave() {
  if (!checkAuth()) return;
  if (!originOk()) {
    server.send(403, "text/plain", "cross-origin request rejected");
    return;
  }
  String ssid = server.arg("ssid");
  if (ssid.length() == 0 || ssid.length() > 32) {  // 802.11 SSID max
    server.send(400, "text/plain", "SSID required (max 32 chars)");
    return;
  }
  // Blank password = keep the stored one (only when the SSID is unchanged —
  // a NEW network with a blank password is genuinely an open network).
  String wpass = server.arg("pass");
  if (wpass.length() == 0 && ssid == settings.wifiSsid()) {
    wpass = settings.wifiPass();
  }
  if (wpass.length() > 64) wpass = wpass.substring(0, 64);  // WPA2 max
  settings.setWifi(ssid, wpass);
  String ntp = server.arg("ntp");
  if (ntp.length() > 64) ntp = ntp.substring(0, 64);
  settings.setNtpServer(ntp);
  // TZ: prefer the custom field; reject junk that can't be a POSIX TZ (must
  // start with a letter, sane length) so a typo can't break timekeeping.
  String tz = server.arg("tzc");
  if (tz.length() == 0) tz = server.arg("tz");
  if (tz.length() > 64 || (tz.length() > 0 && !isalpha(tz[0]))) tz = "";
  settings.setTz(tz);  // empty falls back to stored/default
  settings.setUse24h(server.hasArg("h24"));
  // Blank MQTT password keeps the stored one so editing other fields is safe.
  String mpass = server.arg("mpass");
  if (mpass.length() == 0) mpass = settings.mqttPass();
  String mhost = server.arg("mhost");
  if (mhost.length() > 64) mhost = mhost.substring(0, 64);
  String muser = server.arg("muser");
  if (muser.length() > 64) muser = muser.substring(0, 64);
  long mport = server.arg("mport").toInt();
  if (mport < 1 || mport > 65535) mport = 1883;
  settings.setMqtt(mhost, (uint16_t)mport, muser, mpass);
  server.send(200, "text/html; charset=utf-8",
              "<html><body style=\"font-family:sans-serif\"><h2>Saved</h2>"
              "<p>Rebooting — the clock will join <b>" + htmlEscape(ssid) +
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
    // Re-announce on every (re)connect — mDNS can go silent after a WiFi
    // drop on this core, which would strand simpleclock.local until reboot.
    MDNS.end();
    if (MDNS.begin("simpleclock")) {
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

// Deliberately narrow: clears ONLY WiFi credentials. MQTT, NTP, and display
// settings survive so re-running setup doesn't lose them.
void WifiPortal::wifiReset() {
  Serial.println("[wifi] reset — clearing WiFi settings");
  settings.clearWifi();
  delay(100);
  ESP.restart();
}
