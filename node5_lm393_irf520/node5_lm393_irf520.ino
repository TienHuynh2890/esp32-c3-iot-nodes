/*
 * NODE 5 (ESP32-C3) - LM393 light/sensor + IRF520 MOSFET
 * GPIO4: LM393 AO (analog)
 * GPIO3: LM393 D0 (digital)
 * GPIO2: IRF520 gate (PWM/digital output)
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#define WIFI_SSID   "YOUR_WIFI_SSID"
#define WIFI_PASS   "YOUR_WIFI_PASSWORD"
#define SERVER_URL  "https://your-server.example.com"
#define DEVICE_TOKEN "YOUR_DEVICE_TOKEN"
#define NODE_ID     "node5-lm393-mosfet"
#define PIN_AO      4
#define PIN_DO      3
#define PIN_MOSFET  2

static bool mosfetOn = false;
static bool digitalState = false;
static int analogVal = 0;

static void applyMosfet() { digitalWrite(PIN_MOSFET, mosfetOn ? HIGH : LOW); }

static String jsonState() {
  String s = "{";
  s += "\"mosfet\":" + String(mosfetOn ? "true" : "false");
  s += ",\"digital\":" + String(digitalState ? "true" : "false");
  s += ",\"analog\":" + String(analogVal);
  s += "}";
  return s;
}
static String payload() {
  String p = "{";
  p += "\"id\":\"" NODE_ID "\",\"firmware\":\"node5_lm393_irf520\",\"version\":1,";
  p += "\"chip\":\"ESP32-C3\",\"ip\":\"" + WiFi.localIP().toString() + "\",";
  p += "\"mac\":\"" + WiFi.macAddress() + "\",\"rssi\":" + String(WiFi.RSSI());
  p += ",\"heap\":" + String(ESP.getFreeHeap()) + ",\"uptime\":" + String(millis()/1000);
  p += ",\"state\":" + jsonState() + "}";
  return p;
}
// Giữ 1 kết nối TLS và tái sử dụng (keep-alive): tránh handshake 5-10s mỗi request
static WiFiClientSecure tls;
static HTTPClient http;

static String httpReq(bool isPost, const String &path, const String &body = "") {
  http.setReuse(true);
  http.setTimeout(20000);
  http.setConnectTimeout(15000);
  if (!http.begin(tls, String(SERVER_URL) + path)) return "";
  http.addHeader("X-Dartc-Token", DEVICE_TOKEN);
  if (isPost) http.addHeader("Content-Type", "application/json");
  int code = isPost ? http.POST(body) : http.GET();
  String r = (code > 0) ? http.getString() : "";
  http.end();
  return r;
}
static String httpGET(const String &path) { return httpReq(false, path); }
static void postJson(const String &path, const String &body) { httpReq(true, path, body); }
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
  // một số board C3 bị méo PA ở 20 dBm -> thử lần lượt các mức
  static const int8_t pw[] = {44, 34, 56, 80};   // 11, 8.5, 14, 20 dBm
  for (int i = 0; i < 4; i++) {
    WiFi.mode(WIFI_STA);
    WiFi.setTxPower((wifi_power_t)pw[i]);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) delay(200);
    if (WiFi.status() == WL_CONNECTED) return;
  }
}
void setup() {
  Serial.begin(115200);
  pinMode(PIN_MOSFET, OUTPUT); pinMode(PIN_DO, INPUT);
  analogReadResolution(12);
  applyMosfet();
  WiFi.setSleep(false);          // giảm độ trễ
  tls.setInsecure();
  ensureWifi();
  Serial.println("NODE5 ready");
}
void loop() {
  ensureWifi();
  pinMode(PIN_DO, INPUT);                      // analogRead() làm mất chế độ digital trên C3
  digitalState = digitalRead(PIN_DO) == HIGH;
  analogVal = analogRead(PIN_AO);

  static uint32_t lastPoll = 0;
  if (millis() - lastPoll > 1500) {
    lastPoll = millis();
    String r = httpGET("/__dartc/wifi/poll?id=" NODE_ID);
    String cmd = jsonStr(r, "cmd");
    if (cmd.length()) {
      bool ok = true; String msg = "ok";
      if (cmd == "relay" || cmd == "led") { mosfetOn = jsonBool(r, "on"); applyMosfet(); msg = mosfetOn ? "mosfet on" : "mosfet off"; }
      else if (cmd == "off") { mosfetOn = false; applyMosfet(); msg = "off"; }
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
    Serial.printf("mosfet=%d do=%d ao=%d\n", mosfetOn, digitalState, analogVal);
  }
  delay(100);
}
