/*
 * NODE 1 (ESP32-C3) - PIR AMS312
 * GPIO4: PIR digital output (HIGH = phát hiện chuyển động)
 * Báo trạng thái lên server qua API /__dartc/wifi/*
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#define WIFI_SSID   "YOUR_WIFI_SSID"
#define WIFI_PASS   "YOUR_WIFI_PASSWORD"
#define SERVER_URL  "https://your-server.example.com"
#define DEVICE_TOKEN "YOUR_DEVICE_TOKEN"
#define NODE_ID     "node1-pir"
#define PIN_PIR     4

static String deviceId = NODE_ID;
static bool motion = false;
static uint32_t lastMotionMs = 0;

static String jsonState() {
  String s = "{";
  s += "\"motion\":" + String(motion ? "true" : "false");
  s += ",\"lastMotionMs\":" + String(lastMotionMs);
  s += "}";
  return s;
}

static void postJson(const String &path, const String &payload) {
  WiFiClientSecure secure; secure.setInsecure();
  HTTPClient http; http.setTimeout(10000); http.setConnectTimeout(8000);
  if (!http.begin(secure, String(SERVER_URL) + path)) return;
  http.addHeader("X-Dartc-Token", DEVICE_TOKEN);
  http.addHeader("Content-Type", "application/json");
  http.POST(payload);
  http.end();
}

static String payload() {
  String p = "{";
  p += "\"id\":\"" + deviceId + "\",";
  p += "\"firmware\":\"node1_pir\",";
  p += "\"version\":1,";
  p += "\"chip\":\"ESP32-C3\",";
  p += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  p += "\"mac\":\"" + WiFi.macAddress() + "\",";
  p += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  p += "\"heap\":" + String(ESP.getFreeHeap()) + ",";
  p += "\"uptime\":" + String(millis() / 1000) + ",";
  p += "\"state\":" + jsonState();
  p += "}";
  return p;
}

static void ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_11dBm);   // PCB C3: 20dBm làm PA méo -> hạ 11dBm
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(250);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_PIR, INPUT);
  ensureWifi();
  Serial.println("NODE1 PIR ready");
}

void loop() {
  ensureWifi();
  bool m = digitalRead(PIN_PIR) == HIGH;
  if (m) lastMotionMs = millis();
  bool changed = (m != motion);
  motion = m;
  static uint32_t lastBeat = 0;
  if (changed || millis() - lastBeat > 5000) {
    lastBeat = millis();
    postJson("/__dartc/wifi/beat", payload());
    Serial.printf("motion=%d rssi=%d\n", motion, WiFi.RSSI());
  }
  delay(100);
}
