/*
 * NODE 2 (ESP32-C3) - RELAY + PIR AMS312 + BH1750
 * GPIO4: RELAY
 * GPIO3: PIR AMS312
 * GPIO2: SDA (BH1750)
 * GPIO1: SCL (BH1750)
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Wire.h>

#define WIFI_SSID   "YOUR_WIFI_SSID"
#define WIFI_PASS   "YOUR_WIFI_PASSWORD"
#define SERVER_URL  "https://your-server.example.com"
#define DEVICE_TOKEN "YOUR_DEVICE_TOKEN"
#define NODE_ID     "node2-relay-lux-pir"
#define PIN_RELAY   4
#define PIN_PIR     3
#define PIN_SDA     2
#define PIN_SCL     1
#define BH1750_ADDR 0x23

static bool relayOn = false;
static bool motion = false;
static float lux = -1;

static void applyRelay() { digitalWrite(PIN_RELAY, relayOn ? HIGH : LOW); }

static float readBH1750() {
  Wire.beginTransmission(BH1750_ADDR);
  Wire.write(0x10); // continuous high-res mode
  if (Wire.endTransmission() != 0) return -1;
  delay(120);
  Wire.requestFrom((uint8_t)BH1750_ADDR, (uint8_t)2);
  if (Wire.available() < 2) return -1;
  uint16_t val = ((uint16_t)Wire.read() << 8) | Wire.read();
  return val / 1.2f;
}

static String jsonState() {
  String s = "{";
  s += "\"relay\":" + String(relayOn ? "true" : "false");
  s += ",\"motion\":" + String(motion ? "true" : "false");
  s += ",\"lux\":" + String(lux, 1);
  s += "}";
  return s;
}

static String payload() {
  String p = "{";
  p += "\"id\":\"" NODE_ID "\",\"firmware\":\"node2_relay_bh1750_pir\",\"version\":1,";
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
  http.end();
  return body;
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
  pinMode(PIN_RELAY, OUTPUT); pinMode(PIN_PIR, INPUT);
  applyRelay();
  Wire.begin(PIN_SDA, PIN_SCL);
  ensureWifi();
  Serial.println("NODE2 ready");
}

void loop() {
  ensureWifi();
  motion = digitalRead(PIN_PIR) == HIGH;
  float l = readBH1750(); if (l >= 0) lux = l;

  static uint32_t lastPoll = 0;
  if (millis() - lastPoll > 1500) {
    lastPoll = millis();
    String r = httpGET("/__dartc/wifi/poll?id=" NODE_ID);
    String cmd = jsonStr(r, "cmd");
    if (cmd.length()) {
      bool ok = true; String msg = "ok";
      if (cmd == "relay") { relayOn = jsonBool(r, "on"); applyRelay(); msg = relayOn ? "relay on" : "relay off"; }
      else if (cmd == "led") { relayOn = jsonBool(r, "on"); applyRelay(); msg = relayOn ? "on" : "off"; }
      else if (cmd == "off") { relayOn = false; applyRelay(); msg = "off"; }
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
    Serial.printf("relay=%d motion=%d lux=%.1f\n", relayOn, motion, lux);
  }
  delay(50);
}
