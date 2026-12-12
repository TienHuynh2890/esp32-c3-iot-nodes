/*
 * NODE 3 (ESP32-C3) - REED + PIR AMS312
 * GPIO4: REED switch
 * GPIO3: PIR AMS312
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#define WIFI_SSID   "YOUR_WIFI_SSID"
#define WIFI_PASS   "YOUR_WIFI_PASSWORD"
#define SERVER_URL  "https://your-server.example.com"
#define DEVICE_TOKEN "YOUR_DEVICE_TOKEN"
#define NODE_ID     "node3-reed-pir"
#define PIN_REED    4
#define PIN_PIR     3

static bool reedClosed = false;
static bool motion = false;

static String jsonState() {
  String s = "{"; 
  s += "\"reed\":" + String(reedClosed ? "true" : "false");
  s += ",\"motion\":" + String(motion ? "true" : "false");
  s += "}";
  return s;
}
static String payload() {
  String p = "{";
  p += "\"id\":\"" NODE_ID "\",\"firmware\":\"node3_reed_pir\",\"version\":1,";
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
static void ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA); WiFi.setTxPower(WIFI_POWER_11dBm); WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t0 = millis(); while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(250);
}
void setup() {
  Serial.begin(115200);
  pinMode(PIN_REED, INPUT_PULLUP);
  pinMode(PIN_PIR, INPUT);
  ensureWifi();
  Serial.println("NODE3 ready");
}
void loop() {
  ensureWifi();
  bool r = digitalRead(PIN_REED) == LOW; // reed đóng -> kéo xuống GND
  bool m = digitalRead(PIN_PIR) == HIGH;
  bool changed = (r != reedClosed) || (m != motion);
  reedClosed = r; motion = m;
  static uint32_t lastBeat = 0;
  if (changed || millis() - lastBeat > 5000) {
    lastBeat = millis();
    postJson("/__dartc/wifi/beat", payload());
    Serial.printf("reed=%d motion=%d\n", reedClosed, motion);
  }
  delay(100);
}
