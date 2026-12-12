/*
 * NODE 6 (ESP32-C3) - RELAY + IR LED
 * GPIO4: RELAY
 * GPIO3: IR LED (digital output)
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#define WIFI_SSID   "YOUR_WIFI_SSID"
#define WIFI_PASS   "YOUR_WIFI_PASSWORD"
#define SERVER_URL  "https://your-server.example.com"
#define DEVICE_TOKEN "YOUR_DEVICE_TOKEN"
#define NODE_ID     "node6-relay-ir"
#define PIN_RELAY   4
#define PIN_IR      3

static bool relayOn = false;
static bool irOn = false;

static void applyOutputs() {
  digitalWrite(PIN_RELAY, relayOn ? HIGH : LOW);
  digitalWrite(PIN_IR, irOn ? HIGH : LOW);
}

static String jsonState() {
  String s = "{";
  s += "\"relay\":" + String(relayOn ? "true" : "false");
  s += ",\"ir\":" + String(irOn ? "true" : "false");
  s += "}";
  return s;
}
static String payload() {
  String p = "{";
  p += "\"id\":\"" NODE_ID "\",\"firmware\":\"node6_relay_ir\",\"version\":1,";
  p += "\"chip\":\"ESP32-C3\",\"ip\":\"" + WiFi.localIP().toString() + "\",";
  p += "\"mac\":\"" + WiFi.macAddress() + "\",\"rssi\":" + String(WiFi.RSSI());
  p += ",\"heap\":" + String(ESP.getFreeHeap()) + ",\"uptime\":" + String(millis()/1000);
  p += ",\"state\":" + jsonState() + "}";
  return p;
}
static void postJson(const String &path, const String &body) {
  WiFiClientSecure secure; secure.setInsecure();
  HTTPClient http; http.setTimeout(10000); http.setConnectTimeout(8000);
  if (!http.begin(secure, String(SERVER_URL) + path)) return;
  http.addHeader("X-Dartc-Token", DEVICE_TOKEN);
  http.addHeader("Content-Type", "application/json");
  http.POST(body); http.end();
}
static String httpGET(const String &path) {
  WiFiClientSecure secure; secure.setInsecure();
  HTTPClient http; http.setTimeout(10000); http.setConnectTimeout(8000);
  if (!http.begin(secure, String(SERVER_URL) + path)) return "";
  http.addHeader("X-Dartc-Token", DEVICE_TOKEN);
  int code = http.GET();
  String body = code > 0 ? http.getString() : "";
  http.end(); return body;
}
static String jsonStr(const String &body, const char *key) {
  String pat = String("\"") + key + "\":\""; int i = body.indexOf(pat); if (i < 0) return "";
  i += pat.length(); int j = body.indexOf('"', i); if (j < 0) return ""; return body.substring(i, j);
}
static bool jsonBool(const String &body, const char *key) {
  String pat = String("\"") + key + "\":"; int i = body.indexOf(pat); if (i < 0) return false;
  return body.substring(i + pat.length(), i + pat.length() + 4) == "true";
}
static void ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA); WiFi.setTxPower(WIFI_POWER_11dBm); WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t0 = millis(); while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(250);
}
void setup() {
  Serial.begin(115200);
  pinMode(PIN_RELAY, OUTPUT); pinMode(PIN_IR, OUTPUT);
  applyOutputs();
  ensureWifi();
  Serial.println("NODE6 ready");
}
void loop() {
  ensureWifi();
  static uint32_t lastPoll = 0;
  if (millis() - lastPoll > 1500) {
    lastPoll = millis();
    String r = httpGET("/__dartc/wifi/poll?id=" NODE_ID);
    String cmd = jsonStr(r, "cmd");
    if (cmd.length()) {
      bool ok = true; String msg = "ok";
      if (cmd == "relay") { relayOn = jsonBool(r, "on"); applyOutputs(); msg = relayOn ? "relay on" : "relay off"; }
      else if (cmd == "led") { irOn = jsonBool(r, "on"); applyOutputs(); msg = irOn ? "ir on" : "ir off"; }
      else if (cmd == "pulse") { irOn = true; applyOutputs(); delay(500); irOn = false; applyOutputs(); msg = "ir pulse"; }
      else if (cmd == "off") { relayOn = false; irOn = false; applyOutputs(); msg = "off"; }
      else if (cmd == "ping") { msg = "pong"; }
      else { ok = false; msg = "unsupported"; }
      String ack = String("{\"id\":\"" NODE_ID "\",\"cmdId\":\"") + jsonStr(r, "cmdId") + "\",\"ok\":" + (ok?"true":"false") + ",\"message\":\"" + msg + "\",\"state\":" + jsonState() + "}";
      postJson("/__dartc/wifi/ack", ack);
    }
  }
  static uint32_t lastBeat = 0;
  if (millis() - lastBeat > 5000) {
    lastBeat = millis();
    postJson("/__dartc/wifi/beat", payload());
    Serial.printf("relay=%d ir=%d\n", relayOn, irOn);
  }
  delay(50);
}
