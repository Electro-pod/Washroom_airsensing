/*
 * ESP32 LoRa Receiver + Firebase Uploader
 * Receives: temperature,humidity,smell_raw
 * Uploads to Firebase Realtime Database
 */

#include <SPI.h>
#include <LoRa.h>
#include <WiFi.h>
#include <HTTPClient.h>

// ---------------- WIFI CONFIG ----------------
#define WIFI_SSID       "Nothing"
#define WIFI_PASSWORD   "123456789"

// Replace with your Firebase URL (no trailing slash)
#define DATABASE_URL    "https://airsensing-55af6-default-rtdb.asia-southeast1.firebasedatabase.app"

// If your Firebase requires authentication, add ?auth=your_secret_key
#define AUTH_PARAM      "" 

// ---------------- LORA CONFIG ----------------
#define LORA_SS   5
#define LORA_RST  32
#define LORA_DIO0 26
#define LORA_BAND 433E6

// ---------------- THRESHOLDS ----------------
const int RAW_SMELL_OK   = 1000;
const int RAW_SMELL_BAD  = 2000;
const float TEMP_THRESHOLD_C = 28.0;

// ---------------- TIMING ----------------
unsigned long lastSend = 0;
const unsigned long sendInterval = 5000;

// ---------------- FUNCTION DECLARATIONS ----------------
void sendDataToFirebase(float t, float h, int smell, const char* status);
void monitorAndSend(float t, float h, int smell);

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(9600);
  while (!Serial);

  Serial.println("Initializing LoRa Receiver...");
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_BAND)) {
    Serial.println("❌ LoRa init failed. Check wiring!");
    while (1);
  }
  Serial.println("✅ LoRa Receiver Initialized!");

  // Connect to Wi-Fi
  Serial.print("Connecting to Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  Serial.println("\n✅ Connected to Wi-Fi!");
  Serial.println("IP Address: " + WiFi.localIP().toString());
}

// ---------------- LOOP ----------------
void loop() {
  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    String incoming = LoRa.readString();
    Serial.println("--------------------------------");
    Serial.println("📥 Received LoRa Data: " + incoming);
    Serial.println("--------------------------------");

    // Parse incoming data (format: t,h,smell)
    float t, h;
    int smell;
    int firstComma = incoming.indexOf(',');
    int secondComma = incoming.indexOf(',', firstComma + 1);

    if (firstComma > 0 && secondComma > 0) {
      t = incoming.substring(0, firstComma).toFloat();
      h = incoming.substring(firstComma + 1, secondComma).toFloat();
      smell = incoming.substring(secondComma + 1).toInt();

      monitorAndSend(t, h, smell);
    } else {
      Serial.println("⚠️ Invalid Data Format!");
    }
  }
}

// ---------------- FUNCTION: monitorAndSend ----------------
void monitorAndSend(float t, float h, int smell) {
  const char* status_text;

  if (smell >= RAW_SMELL_BAD) {
    status_text = "CRITICAL - High Smell Detected";
  } else if (smell >= RAW_SMELL_OK) {
    status_text = "POOR - Needs Attention";
  } else {
    status_text = "GOOD - Clean Air";
  }

  if (t >= TEMP_THRESHOLD_C) {
    if (smell < RAW_SMELL_BAD)
      status_text = "CRITICAL - High Temperature";
    else
      status_text = "CRITICAL - Smell & High Temp";
  }

  sendDataToFirebase(t, h, smell, status_text);

  Serial.printf("T: %.1f°C | H: %.1f%% | Smell: %d | Status: %s\n",
                t, h, smell, status_text);
}

// ---------------- FUNCTION: sendDataToFirebase ----------------
void sendDataToFirebase(float t, float h, int smell, const char* status) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("⚠️ Wi-Fi disconnected! Reconnecting...");
    WiFi.reconnect();
    return;
  }

  // Prepare JSON
  String json = "{";
  json += "\"temperature\":" + String(t, 1) + ",";
  json += "\"humidity\":" + String(h, 1) + ",";
  json += "\"smell_raw\":" + String(smell) + ",";
  json += "\"status_text\":\"" + String(status) + "\",";
  json += "\"timestamp\":" + String(millis());
  json += "}";

  // Build Firebase path
  String url = String(DATABASE_URL) + "/washroom/status.json" + AUTH_PARAM;

  // Send HTTP PUT
  HTTPClient http;
  http.begin(url);
  http.addHeader("Content-Type", "application/json");

  int httpCode = http.PUT(json);
  if (httpCode > 0) {
    Serial.printf("✅ Data sent to Firebase! (HTTP %d)\n", httpCode);
  } else {
    Serial.printf("❌ HTTP Error: %s\n", http.errorToString(httpCode).c_str());
  }
  http.end();
}
