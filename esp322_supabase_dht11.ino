#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>    

// ========== CONFIGURATION ==========
const char* ssid = "8";
const char* password = "12345678";

const char* supabase_url = "https://xyihdtagtxfscdvoeczk.supabase.co";
const char* supabase_anon_key = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpc3MiOiJzdXBhYmFzZSIsInJlZiI6Inh5aWhkdGFndHhmc2Nkdm9lY3prIiwicm9sZSI6ImFub24iLCJpYXQiOjE3NzQ4NTkxMDYsImV4cCI6MjA5MDQzNTEwNn0.d-324NGb_7cjvqn-fFtFC-6zWQjCG1v09xu7hM_J_mc";
const char* supabase_table = "sensor_readings";

#define DHTPIN 4
#define DHTTYPE DHT11

WebServer server(80);
DHT dht(DHTPIN, DHTTYPE);

float temperature = 0;
float humidity = 0;
bool sensorOK = true;
unsigned long lastReadTime = 0;
const unsigned long readInterval = 50000;
unsigned long lastWiFiCheck = 0;
const unsigned long wifiCheckInterval = 30000;
// ===================================

void sendToSupabase(float temp, float hum, bool ok) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[Supabase] WiFi not connected, skipping POST");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String endpoint = String(supabase_url) + "/rest/v1/" + supabase_table;
  http.begin(client, endpoint);

  http.addHeader("Content-Type", "application/json");
  http.addHeader("apikey", supabase_anon_key);
  http.addHeader("Authorization", "Bearer " + String(supabase_anon_key));
  http.addHeader("Prefer", "return=minimal");

  String payload = "{";
  payload += "\"temperature\":" + String(temp, 1) + ",";
  payload += "\"humidity\":" + String(hum, 1) + ",";
  payload += "\"sensor_ok\":" + String(ok ? "true" : "false");
  payload += "}";

  Serial.println("[Supabase] Sending payload: " + payload);

  int httpCode = http.POST(payload);
  if (httpCode > 0) {
    Serial.printf("[Supabase] HTTP Response Code: %d\n", httpCode);
    if (httpCode == 201) {
      Serial.println("[Supabase] Data inserted successfully.");
    } else {
      Serial.println("[Supabase] Response body: " + http.getString());
    }
  } else {
    Serial.printf("[Supabase] POST Error: %s\n", http.errorToString(httpCode).c_str());
  }
  http.end();
}

void handleRoot() {
  String html = "<html><body style='font-family:sans-serif;padding:20px'>";
  html += "<h2>ESP32 Local Dashboard</h2>";
  html += "<p><b>Temperature:</b> " + String(temperature, 1) + " &deg;C</p>";
  html += "<p><b>Humidity:</b> " + String(humidity, 1) + " %</p>";
  html += "<p><b>Sensor OK:</b> " + String(sensorOK ? "Yes" : "No") + "</p>";
  html += "<p><i>Data is also being sent to Supabase every 10 seconds.</i></p>";
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void handleData() {
  String json = "{";
  json += "\"temperature\":" + String(temperature, 1) + ",";
  json += "\"humidity\":" + String(humidity, 1) + ",";
  json += "\"sensor_ok\":" + String(sensorOK ? "true" : "false");
  json += "}";
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=============================");
  Serial.println("  ESP32 DHT11 + Supabase");
  Serial.println("=============================");

  dht.begin();
  Serial.println("[DHT] Sensor initialized on pin " + String(DHTPIN));

  Serial.print("[WiFi] Connecting to: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    attempts++;
    if (attempts > 40) {
      Serial.println("\n[WiFi] Failed to connect. Restarting...");
      ESP.restart();
    }
  }
  Serial.println("\n[WiFi] Connected!");
  Serial.print("[WiFi] IP Address: ");
  Serial.println(WiFi.localIP());
  Serial.print("[WiFi] Signal Strength (RSSI): ");
  Serial.print(WiFi.RSSI());
  Serial.println(" dBm");

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
  Serial.println("[Server] Local web server started.");

  delay(2000);
}

void loop() {
  server.handleClient();

  // Periodic WiFi reconnect check
  if (millis() - lastWiFiCheck >= wifiCheckInterval) {
    lastWiFiCheck = millis();
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("[WiFi] Connection lost. Reconnecting...");
      WiFi.reconnect();
    }
  }

  // Read sensor and send to Supabase
  if (millis() - lastReadTime >= readInterval) {
    lastReadTime = millis();

    float newTemp = dht.readTemperature();
    float newHum = dht.readHumidity();

    if (!isnan(newTemp) && !isnan(newHum)) {
      temperature = newTemp;
      humidity = newHum;
      sensorOK = true;
      Serial.printf("[DHT] Temperature: %.1f°C | Humidity: %.1f%%\n", temperature, humidity);
    } else {
      sensorOK = false;
      Serial.println("[DHT] ERROR: Failed to read sensor (NaN received)!");
    }

    sendToSupabase(temperature, humidity, sensorOK);
  }
}
