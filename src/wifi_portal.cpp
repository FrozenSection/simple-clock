#include "wifi_portal.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <ElegantOTA.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"
#include "dimming.h"
#include "eventlog.h"
#include "mqtt_ha.h"
#include "seg_display.h"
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
:root{color-scheme:light dark}
body{font-family:-apple-system,system-ui,"Segoe UI",Roboto,sans-serif;
max-width:440px;margin:28px auto;padding:0 16px;line-height:1.45}
h2{font-weight:600;letter-spacing:.01em;margin:0 0 14px}
h2::before{content:"";display:inline-block;width:10px;height:10px;
border-radius:50%;background:#e53935;margin-right:10px}
h3{margin:30px 0 2px;font-size:13px;font-weight:600;text-transform:uppercase;
letter-spacing:.08em;color:#e53935}
label{display:block;margin:14px 0 5px;font-size:14px}
input[type=text],input[type=password],input[type=number],select{width:100%;
padding:9px 10px;box-sizing:border-box;font-size:15px;border:1px solid
rgba(128,128,128,.45);border-radius:8px;background:transparent;color:inherit}
input:focus,select:focus{outline:2px solid #e53935;outline-offset:0;border-color:transparent}
button{margin-top:22px;padding:12px 28px;font-size:15px;font-weight:600;
color:#fff;background:#c62828;border:0;border-radius:8px;cursor:pointer}
button:active{transform:scale(.98)}
small{color:rgba(128,128,128,.9);font-weight:400;text-transform:none;letter-spacing:0}
a{color:#e53935}
.st{font-size:13px;line-height:1.7;background:rgba(128,128,128,.12);
border-radius:10px;padding:10px 14px;font-variant-numeric:tabular-nums}
#clk{font-size:58px;font-weight:600;color:#e53935;text-align:center;
margin:4px 0 14px;font-variant-numeric:tabular-nums;letter-spacing:.03em}
#clk small{font-size:20px;color:rgba(229,57,53,.7);font-weight:400}
</style></head><body><h2>Simple Clock</h2>
<div id="clk">--:--:--</div>
<div class="st">v%FW% &middot; up %UP% &middot; %IP% &middot; %RSSI% dBm<br>
MQTT: %MQ% &middot; NTP: %NTPST% &middot; %LUX% lx &middot; brightness %BRI%</div>
<form method="POST" action="/save">
<h3>Clock</h3>
<label><input type="checkbox" name="h24" %H24%> 24-hour display</label>
<label>Timezone</label>
<select name="tz">%TZOPTS%</select>
<label>Custom POSIX TZ <small>(advanced — overrides the selection if filled)</small></label>
<input type="text" name="tzc" value="%TZC%" placeholder="EST5EDT,M3.2.0,M11.1.0">
<label>NTP server</label>
<input type="text" name="ntp" value="%NTP%">
<label>Minimum brightness <small>(0-15, floor for auto-dim)</small></label>
<input type="number" name="minbri" min="0" max="15" step="1" value="%MINB%">
<label>Night blank below lux <small>(0 = never blank)</small></label>
<input type="number" name="nightlux" min="0" max="100" step="0.5" value="%NLUX%">
<label>Lux scale factor <small>(window/recess compensation, 1.0 = none)</small></label>
<input type="number" name="luxscale" min="0.1" max="5" step="0.05" value="%LSCALE%">
<label>Brightness boost <small>(-5 to +5 — offsets the auto-dim curve, e.g. for a tinted cover panel)</small></label>
<input type="number" name="boost" min="-5" max="5" step="1" value="%BOOST%">
<h3>WiFi</h3>
<label>Network</label>
<input type="text" name="ssid" list="nets" value="%SSID%" required>
<datalist id="nets">%OPTS%</datalist>
<label>Password</label>
<input type="password" name="pass" placeholder="(unchanged if blank)">
<h3>Home Assistant (MQTT)</h3>
<label>Broker host <small>(blank = MQTT off)</small></label>
<input type="text" name="mhost" value="%MHOST%" placeholder="homeassistant.local">
<label>Broker port</label>
<input type="text" name="mport" value="%MPORT%">
<label>Username</label>
<input type="text" name="muser" value="%MUSER%">
<label>Password</label>
<input type="password" name="mpass" placeholder="(unchanged if blank)">
<button>Save</button>
<p><small>Clock settings apply immediately; WiFi and MQTT changes reboot the
clock.</small></p>
</form>
<p><a href="/update">Firmware update</a> &middot; <a href="/status">Status JSON</a> &middot; <a href="/log">Event log</a></p>
<script>
var h24=%H24JS%,t=null;
function pad(n){return n<10?"0"+n:n}
function draw(){
  if(!t){return}
  var h=t[0],ap="";
  if(!h24){ap=h>=12?" PM":" AM";h=h%12;if(h===0)h=12}
  document.getElementById("clk").innerHTML=
    (h24?pad(h):h)+":"+pad(t[1])+":"+pad(t[2])+(ap?"<small>"+ap+"</small>":"");
}
function tick(){
  if(!t){return}
  if(++t[2]>59){t[2]=0;if(++t[1]>59){t[1]=0;t[0]=(t[0]+1)%24}}
  draw();
}
function sync(){
  fetch("/status").then(function(r){return r.json()}).then(function(j){
    if(j.local_time){t=j.local_time.split(":").map(Number);draw()}
  }).catch(function(){});
}
sync();setInterval(tick,1000);setInterval(sync,60000);
</script>
</body></html>)HTML";

// Short uptime/age formatter for the status line.
static void fmtAge(time_t seconds, char *out, size_t n) {
  if (seconds < 0) seconds = 0;
  if (seconds < 60) snprintf(out, n, "%lds", (long)seconds);
  else if (seconds < 3600) snprintf(out, n, "%ldm", (long)(seconds / 60));
  else if (seconds < 86400) snprintf(out, n, "%ldh", (long)(seconds / 3600));
  else snprintf(out, n, "%ldd", (long)(seconds / 86400));
}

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
  ElegantOTA.onStart([] { logEvent("OTA update started"); });
  ElegantOTA.onEnd([](bool ok) {
    logEvent("OTA %s", ok ? "flashed ok — rebooting" : "FAILED");
  });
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
  server.on("/status", HTTP_GET, [this] { handleStatus(); });
  server.on("/log", HTTP_GET, [this] {
    if (!checkAuth()) return;
    server.send(200, "text/plain; charset=utf-8", eventLogText());
  });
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

  char up[8];
  fmtAge(esp_timer_get_time() / 1000000LL, up, sizeof(up));
  String ntpSt = "not synced";
  if (timekeeping.ntpSynced()) {
    char age[8];
    fmtAge(time(nullptr) - timekeeping.lastSyncAt(), age, sizeof(age));
    ntpSt = String(age) + " ago (" +
            String(timekeeping.lastDrift()) + "s) " + timekeeping.tzAbbrev();
  }

  String page = FPSTR(PAGE_TEMPLATE);
  page.replace("%FW%", FIRMWARE_VERSION);
  page.replace("%UP%", up);
  page.replace("%IP%", ipString());
  page.replace("%RSSI%", String(_connected ? WiFi.RSSI() : 0));
  page.replace("%MQ%", !mqttHA.enabled() ? "off"
                       : (mqttHA.connected() ? "connected" : "connecting"));
  page.replace("%NTPST%", ntpSt);
  page.replace("%LUX%", String(autoDim.lux(), 0));
  page.replace("%BRI%", segDisplay.enabled()
                            ? (autoDim.displayOff() ? String("night blank")
                                                    : String(autoDim.level()))
                            : String("display off"));
  page.replace("%SSID%", htmlEscape(settings.wifiSsid()));
  page.replace("%OPTS%", opts);
  page.replace("%NTP%", htmlEscape(settings.ntpServer()));
  page.replace("%TZOPTS%", tzOpts);
  page.replace("%TZC%", tzMatched ? "" : htmlEscape(settings.tz()));
  page.replace("%H24%", settings.use24h() ? "checked" : "");
  page.replace("%MINB%", String(settings.minBrightness()));
  page.replace("%NLUX%", String(settings.nightBlankLux(), 1));
  page.replace("%LSCALE%", String(settings.luxScale(), 2));
  page.replace("%BOOST%", String(settings.brightnessBoost()));
  page.replace("%H24JS%", settings.use24h() ? "true" : "false");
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

  // Snapshot the reboot-requiring settings before writing.
  String oldSsid = settings.wifiSsid(), oldWpass = settings.wifiPass();
  String oldMhost = settings.mqttHost(), oldMuser = settings.mqttUser();
  String oldMpass = settings.mqttPass();
  uint16_t oldMport = settings.mqttPort();

  settings.setWifi(ssid, wpass);
  String ntp = server.arg("ntp");
  if (ntp.length() > 64) ntp = ntp.substring(0, 64);
  String oldNtp = settings.ntpServer();
  settings.setNtpServer(ntp);
  // TZ: prefer the custom field; a value that can't be a POSIX TZ (too long,
  // doesn't start with a letter) PRESERVES the previous timezone — a typo
  // must never silently reset the clock to the default zone.
  String oldTz = settings.tz();
  String tz = server.arg("tzc");
  if (tz.length() == 0) tz = server.arg("tz");
  if (tz.length() > 64 || (tz.length() > 0 && !isalpha(tz[0]))) tz = oldTz;
  settings.setTz(tz);
  settings.setUse24h(server.hasArg("h24"));
  settings.setMinBrightness((uint8_t)constrain(server.arg("minbri").toInt(), 0L, 15L));
  settings.setNightBlankLux(constrain(server.arg("nightlux").toFloat(), 0.0f, 100.0f));
  float lscale = server.arg("luxscale").toFloat();
  settings.setLuxScale(lscale > 0 ? lscale : 1.0f);
  settings.setBrightnessBoost((int8_t)constrain(server.arg("boost").toInt(), -5L, 5L));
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

  // WiFi/MQTT changes need the reboot; everything else applies live.
  bool reboot = settings.wifiSsid() != oldSsid || settings.wifiPass() != oldWpass ||
                settings.mqttHost() != oldMhost || settings.mqttPort() != oldMport ||
                settings.mqttUser() != oldMuser || settings.mqttPass() != oldMpass;
  if (reboot) {
    server.send(200, "text/html; charset=utf-8",
                "<html><body style=\"font-family:sans-serif\"><h2>Saved</h2>"
                "<p>Rebooting — the clock will join <b>" + htmlEscape(ssid) +
                "</b>.</p></body></html>");
    logEvent("settings saved (WiFi/MQTT changed) — rebooting");
    delay(800);
    ESP.restart();
    return;
  }

  autoDim.setMinLevel(settings.minBrightness());
  autoDim.setBlankLux(settings.nightBlankLux());
  autoDim.setLuxScale(settings.luxScale());
  autoDim.setBoost(settings.brightnessBoost());
  if (settings.tz() != oldTz || settings.ntpServer() != oldNtp) {
    timekeeping.applyTimeConfig();
  }
  mqttHA.syncControlStates();  // keep the HA knobs in agreement
  logEvent("clock settings saved via portal, applied live");
  server.send(200, "text/html; charset=utf-8",
              "<html><body style=\"font-family:sans-serif\"><h2>Saved</h2>"
              "<p>Applied immediately — no reboot needed.</p>"
              "<p><a href=\"/\">Back to settings</a></p></body></html>");
}

// Machine-readable health for remote check-ins. Auth'd in STA mode; open in
// AP mode by design — checkAuth() waives auth there, same as the setup form,
// because AP mode implies physical presence.
void WifiPortal::handleStatus() {
  if (!checkAuth()) return;
  time_t ntpAge = timekeeping.ntpSynced()
                      ? time(nullptr) - timekeeping.lastSyncAt()
                      : -1;
  char localTime[10] = "";
  struct tm lt;
  if (timekeeping.localTime(lt)) {
    snprintf(localTime, sizeof(localTime), "%02d:%02d:%02d", lt.tm_hour,
             lt.tm_min, lt.tm_sec);
  }
  char buf[560];
  snprintf(buf, sizeof(buf),
           "{\"fw\":\"%s\",\"boot_count\":%lu,\"reset_reason\":\"%s\","
           "\"uptime_s\":%lld,\"heap_free\":%u,"
           "\"ip\":\"%s\",\"rssi\":%d,\"mqtt\":\"%s\","
           "\"ntp_age_s\":%ld,\"rtc_drift_s\":%ld,\"tz\":\"%s\","
           "\"local_time\":\"%s\",\"time_valid\":%s,\"lux\":%.1f,\"brightness\":%d,"
           "\"display_on\":%s,\"night_blank\":%s,\"i2c_errors\":%lu}",
           FIRMWARE_VERSION, (unsigned long)settings.bootCount(),
           resetReasonName(), esp_timer_get_time() / 1000000LL,
           ESP.getFreeHeap(), ipString().c_str(),
           _connected ? WiFi.RSSI() : 0,
           !mqttHA.enabled() ? "off"
                             : (mqttHA.connected() ? "connected" : "connecting"),
           (long)ntpAge, timekeeping.lastDrift(), timekeeping.tzAbbrev(),
           localTime,
           timekeeping.timeValid() ? "true" : "false", autoDim.lux(),
           autoDim.displayOff() ? 0 : autoDim.level(),
           segDisplay.enabled() ? "true" : "false",
           autoDim.displayOff() ? "true" : "false",
           (unsigned long)autoDim.readErrors());
  server.send(200, "application/json", buf);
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
    logEvent("WiFi connected, %s, %d dBm", WiFi.localIP().toString().c_str(),
             WiFi.RSSI());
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
    logEvent("WiFi connection lost");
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
  logEvent("WiFi settings cleared — rebooting to setup");
  settings.clearWifi();
  delay(100);
  ESP.restart();
}
