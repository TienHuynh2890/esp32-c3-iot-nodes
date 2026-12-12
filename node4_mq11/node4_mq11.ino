/*
 * NODE 4 (ESP32-C3) - MQ-11 (gas)
 * GPIO3: MQ11 Digital (D0) - LOW khi co gas
 * GPIO4: MQ11 Analog (A0) - ADC
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#define WIFI_SSID   "YOUR_WIFI_SSID"
#define WIFI_PASS   "YOUR_WIFI_PASSWORD"
#define SERVER_URL  "https://your-server.example.com"
#define DEVICE_TOKEN "YOUR_DEVICE_TOKEN"
#define NODE_ID     "node4-mq11"
#define PIN_D0      3
#define PIN_AO      4

static bool gasDigital = false;
static int gasAnalog = 0;

static String jsonState() {
  String s = "{";
  s += "\"gasDetected\":" + String(gasDigital ? "true" : "false");
  s += ",\"analog\":" + String(gasAnalog);
  s += "}";
  return s;
}
static String payload() {
  String p = "{";
  p += "\"id\":\"" NODE_ID "\",\"firmware\":\"node4_mq11\",\"version\":1,";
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
  pinMode(PIN_D0, INPUT);
  analogReadResolution(12);
  ensureWifi();
  Serial.println("NODE4 MQ11 ready");
}
void loop() {
  ensureWifi();
  pinMode(PIN_D0, INPUT);                      // analogRead() làm mất chế độ digital trên C3
  gasDigital = digitalRead(PIN_D0) == LOW;     // module MQ11: D0 = LOW khi có gas
  gasAnalog = analogRead(PIN_AO);
  static uint32_t lastBeat = 0;
  static int lastA = -999;
  if (abs(gasAnalog - lastA) > 50 || millis() - lastBeat > 5000) {
    lastA = gasAnalog; lastBeat = millis();
    postJson("/__dartc/wifi/beat", payload());
    Serial.printf("gasD=%d (D0=%d) analog=%d\n", gasDigital, digitalRead(PIN_D0), gasAnalog);
  }
  delay(200);
}
