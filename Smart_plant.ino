/* Connections
Relay  -> D3
Button -> D7
Soil   -> A0
Temp   -> D4
*/

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <DHT.h>

// WiFi Credentials
const char* ssid = "Monalisa";
const char* password = "bfep2117";

// Server URL (Make sure the IP is correct)
//const char* serverUrl = "http://192.168.173.40:8080/api/sensor-data/post"; 
const char* serverUrl = "http://192.168.82.40:8080/api/sensor-data/post"; 

// Define Pins
#define SOIL_SENSOR A0         
#define RELAY_PIN D3  
#define BUTTON_PIN D7  
#define DHT_PIN D4       

// DHT Sensor Setup
DHT dht(DHT_PIN, DHT11);

// Timer Variables
unsigned long previousMillis = 0;
const long interval = 1000;  // Read sensors every 1 second

// Initial States
int relayState = HIGH;  // Default OFF (if relay is active LOW)
bool manualMode = false; // Default: Auto Mode
int lastButtonState = HIGH;

// Soil Moisture Threshold
const int SOIL_MOISTURE_THRESHOLD = 30;

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, relayState);  // Ensure relay is off initially
  
  pinMode(BUTTON_PIN, INPUT_PULLUP);  // Internal pull-up enabled
  
  dht.begin();

  // Connect to WiFi
  connectToWiFi();
}

void loop() {
  unsigned long currentMillis = millis();

  // Reconnect WiFi if disconnected
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected! Attempting reconnection...");
    connectToWiFi();
  }
// 🟡 Check button state on every loop
  checkManualButton(); 
  // Execute every 1 second
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;

    // Read temperature and humidity
    float humidity = dht.readHumidity();
    float temperature = dht.readTemperature();
    
    // Read soil moisture
    int soilMoisture = analogRead(SOIL_SENSOR);
    soilMoisture = map(soilMoisture, 0, 1023, 100, 0);  

    // Automatic relay control (if not in manual mode)
    if (!manualMode) {
      relayState = (soilMoisture < SOIL_MOISTURE_THRESHOLD) ? LOW : HIGH;
      digitalWrite(RELAY_PIN, relayState);
    }

    // Send data to the server
    int httpResponseCode = -1;
    String serverResponse = "No response";
    
    if (WiFi.status() == WL_CONNECTED) {
      WiFiClient client;
      HTTPClient http;

      http.begin(client, serverUrl);
      http.addHeader("Content-Type", "application/json");

      StaticJsonDocument<200> jsonDoc;
      jsonDoc["temperature"] = isnan(temperature) ? 0 : temperature;
      jsonDoc["humidity"] = isnan(humidity) ? 0 : humidity;
      jsonDoc["soilMoisture"] = soilMoisture;
      jsonDoc["relayState"] = (relayState == LOW) ? 1 : 0;  // Ensure 1 = ON, 0 = OFF

      String requestData;
      serializeJson(jsonDoc, requestData);
      
      httpResponseCode = http.POST(requestData);
      serverResponse = http.getString();

      http.end();
    }

    // Print all values in one line
    Serial.print("Temp: "); Serial.print(temperature);
    Serial.print("°C | Humi: "); Serial.print(humidity);
    Serial.print("% | Moist: "); Serial.print(soilMoisture);
    Serial.print("% | Relay: "); Serial.print(relayState == LOW ? "ON" : "OFF");
    Serial.print(" | HTTP: "); Serial.print(httpResponseCode);
    Serial.print(" | Server: "); Serial.println(serverResponse);
  }
}

// Function to connect to WiFi
void connectToWiFi() {
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected to WiFi");
  } else {
    Serial.println("\nWiFi Connection Failed!");
  }
}

// Function to check the manual button press
void checkManualButton() {
  int buttonState = digitalRead(BUTTON_PIN);
  
  if (buttonState == LOW && lastButtonState == HIGH) {  // Button press detected
    manualMode = !manualMode;  // Toggle mode

    if (manualMode) {
      Serial.println("Manual Mode Activated! Toggling Motor.");
      relayState = !relayState; // Toggle motor state manually
    } else {
      Serial.println("Automatic Mode Activated!");
    }

    digitalWrite(RELAY_PIN, relayState);
  }

  lastButtonState = buttonState;
}
