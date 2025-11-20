#include <WiFi.h>
#include <HTTPClient.h>
#include <DHT.h>

// ======================= 1. WIFI & FIREBASE CONFIG =========================
#define WIFI_SSID       "VIGNANA DHARA"
#define WIFI_PASSWORD   "Viglib@1234"

// Replace with your Realtime Database URL (no trailing slash)
#define DATABASE_URL    "https://smell-detection-4c7b0-default-rtdb.firebaseio.com"

// If your database has authentication, append ?auth=<YOUR_DATABASE_SECRET>
#define AUTH_PARAM      ""  // Example: "?auth=your_secret_key"

// ======================= 2. SENSOR CONFIG =========================
#define DHTPIN          17
#define DHTTYPE         DHT11
#define MQ135_PIN       14

DHT dht(DHTPIN, DHTTYPE);

// Threshold values
const int RAW_SMELL_OK   = 1000;
const int RAW_SMELL_BAD  = 2000;
const float TEMP_THRESHOLD_C = 28.0;

// ======================= 3. TIMING =========================
unsigned long lastSend = 0;
const unsigned long sendInterval = 5000; // 5 seconds

// ======================= 4. FUNCTIONS =========================

void sendDataToFirebase(float t, float h, int smell, const char* status) {
  // Prepare JSON payload
  String json = "{";
  json += "\"temperature\":" + String(t, 1) + ",";
  json += "\"humidity\":" + String(h, 1) + ",";
  json += "\"smell_raw\":" + String(smell) + ",";
  json += "\"status_text\":\"" + String(status) + "\",";
  json += "\"timestamp\":" + String(millis()) + "}";

  // Build Firebase path
  String url = String(DATABASE_URL) + "/washroom/status.json" + AUTH_PARAM;

  // Send data via HTTP PUT (updates the node)
  HTTPClient http;
  http.begin(url);
  http.addHeader("Content-Type", "application/json");

  int httpCode = http.PUT(json);
  if (httpCode > 0) {
    Serial.printf("✅ Data sent! HTTP Response: %d\n", httpCode);
  } else {
    Serial.printf("❌ HTTP Error: %s\n", http.errorToString(httpCode).c_str());
  }

  http.end();
}

void monitorAndSend() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  int mq135_raw = analogRead(MQ135_PIN);

  if (isnan(h) || isnan(t)) {
    Serial.println("⚠️ Failed to read from DHT sensor.");
    return;
  }

  const char* status_text;
  if (mq135_raw >= RAW_SMELL_BAD) {
    status_text = "CRITICAL - High Smell Detected";
  } else if (mq135_raw >= RAW_SMELL_OK) {
    status_text = "POOR - Needs Attention";
  } else {
    status_text = "GOOD - Clean Air";
  }

  if (t >= TEMP_THRESHOLD_C) {
    if (mq135_raw < RAW_SMELL_BAD)
      status_text = "CRITICAL - High Temperature";
    else
      status_text = "CRITICAL - Smell & High Temp";
  }

  sendDataToFirebase(t, h, mq135_raw, status_text);

  Serial.printf("T: %.1f°C, H: %.1f%%, Smell Raw: %d | Status: %s\n",
                t, h, mq135_raw, status_text);
}

// ======================= 5. SETUP =========================
void setup() {
  Serial.begin(115200);
  dht.begin();
  pinMode(MQ135_PIN, INPUT);

  Serial.println("MQ-135 warming up for 60 seconds...");
  delay(60000);

  Serial.print("Connecting to Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  Serial.println("\n✅ Connected! IP: " + WiFi.localIP().toString());
}

// ======================= 6. LOOP =========================
void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    if (millis() - lastSend > sendInterval) {
      lastSend = millis();
      monitorAndSend();
    }
  } else {
    Serial.println("⚠️ Wi-Fi disconnected! Reconnecting...");
    WiFi.reconnect();
  }
}