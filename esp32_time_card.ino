#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>

#include "credentials.h" // Loads secrets and API URL
#include "index.h"       // Loads web dashboard layout

// Timing & State Machine Variables
unsigned long lastScanTime = 0;
const unsigned long scanInterval = 10000;      // Scan every 10 seconds
const unsigned long timeoutThreshold = 300000; // 5 minutes absence threshold

enum TrackingState { ABSENT, PRESENT, TIMEOUT_PENDING };
TrackingState currentState = ABSENT;
unsigned long absenceTimer = 0;
int activeSessionId = -1; 

AsyncWebServer server(80);
NimBLEScan* pBLEScan;

// --- NEON POSTGRES API HELPERS ---
void sendClockInToNeon() {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    
    http.begin(client, neonApiUrl);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", "Bearer " + neonApiKey);
    http.addHeader("Prefer", "return=representation");

    String payload = "{\"status\": \"PRESENT\", \"check_in\": \"now()\"}";
    int httpResponseCode = http.POST(payload);
    
    if (httpResponseCode > 0) {
      String response = http.getString();
      JsonDocument doc;
      deserializeJson(doc, response);
      if (doc.is<JsonArray>() && doc.size() > 0) {
        activeSessionId = doc[0]["id"];
      }
      Serial.println("Clock-In logged successfully to Neon.");
    }
    http.end();
  }
}

void sendClockOutToNeon() {
  if (WiFi.status() == WL_CONNECTED && activeSessionId != -1) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    
    String url = neonApiUrl + "?id=eq." + String(activeSessionId);
    http.begin(client, url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", "Bearer " + neonApiKey);

    String payload = "{\"status\": \"ABSENT\", \"check_out\": \"now()\"}";
    int httpResponseCode = http.sendRequest("PATCH", payload);
    
    if (httpResponseCode > 0) {
      Serial.println("Clock-Out locked successfully in Neon.");
    }
    http.end();
    activeSessionId = -1;
  }
}

// --- BLE CALLBACKS ---
bool deviceFound = false;
class MyScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* advertisedDevice) override {
    std::string devName = advertisedDevice->getName();
    if (devName.find(targetDeviceName.c_str()) != std::string::npos) {
      deviceFound = true;
    }
  }
};

void setup() {
  Serial.begin(115200);
  
  // Connect Wi-Fi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected. IP Address: " + WiFi.localIP().toString());

  // Initialize BLE
  NimBLEDevice::init("");
  pBLEScan = NimBLEDevice::getScan();
  pBLEScan->setScanCallbacks(new MyScanCallbacks());
  pBLEScan->setInterval(45);
  pBLEScan->setWindow(15);
  pBLEScan->setActiveScan(true);

  // Web Server Routes
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/html", index_html);
  });

  server.on("/status", HTTP_GET, [](AsyncWebServerRequest *request){
    String stateStr = (currentState == PRESENT) ? "PRESENT" : "ABSENT";
    
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.begin(client, neonApiUrl + "?order=id.desc&limit=7");
    http.addHeader("Authorization", "Bearer " + neonApiKey);
    
    String logsJson = "[]";
    if (http.GET() > 0) {
      logsJson = http.getString();
    }
    http.end();

    String jsonResponse = "{\"state\":\"" + stateStr + "\", \"logs\":" + logsJson + "}";
    request->send(200, "application/json", jsonResponse);
  });

  server.on("/manual", HTTP_POST, [](AsyncWebServerRequest *request){
    String checkIn = "";
    String checkOut = "";
    if (request->hasParam("check_in", true)) checkIn = request->getParam("check_in", true)->value();
    if (request->hasParam("check_out", true)) checkOut = request->getParam("check_out", true)->value();

    if (WiFi.status() == WL_CONNECTED && checkIn != "") {
      WiFiClientSecure client;
      client.setInsecure();
      HTTPClient http;
      http.begin(client, neonApiUrl);
      http.addHeader("Content-Type", "application/json");
      http.addHeader("Authorization", "Bearer " + neonApiKey);

      checkIn.replace("T", " ");
      checkOut.replace("T", " ");

      String payload = "{\"status\": \"MANUAL\", \"check_in\": \"" + checkIn + "\"";
      if (checkOut != "") {
        payload += ", \"check_out\": \"" + checkOut + "\"";
      }
      payload += "}";
      
      http.POST(payload);
      http.end();
    }
    request->redirect("/");
  });

  server.begin();
}

void loop() {
  unsigned long currentMillis = millis();

  if (currentMillis - lastScanTime >= scanInterval) {
    lastScanTime = currentMillis;
    deviceFound = false;
    
    pBLEScan->start(3000, false);

    if (deviceFound) {
      if (currentState == ABSENT) {
        currentState = PRESENT;
        sendClockInToNeon();
      }
      if (currentState == TIMEOUT_PENDING) {
        currentState = PRESENT;
      }
    } else {
      if (currentState == PRESENT) {
        currentState = TIMEOUT_PENDING;
        absenceTimer = currentMillis;
      } else if (currentState == TIMEOUT_PENDING) {
        if (currentMillis - absenceTimer >= timeoutThreshold) {
          currentState = ABSENT;
          sendClockOutToNeon();
        }
      }
    }
    pBLEScan->clearResults();
  }
}