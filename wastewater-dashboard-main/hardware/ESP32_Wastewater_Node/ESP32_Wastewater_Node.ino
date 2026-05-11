#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// ==============================================================================
// 🌐 CONFIGURATION
// ==============================================================================
const char* ssid     = "Airtel_Dhanush";
const char* password = "kgds130167";

const String serverUrl = "http://192.168.1.XXX:3001/api/data";

// ==============================================================================
// 🔌 HARDWARE PINS
// ==============================================================================
const int PIN_PH        = 32;
const int PIN_TURBIDITY = 35;
const int PIN_TEMP_DS   = 4;   // ← DS18B20 DATA pin (GPIO 4, change if needed)

const int RELAY_ACID      = 23;
const int RELAY_BASE      = 19;
const int RELAY_COAGULANT = 18;

float phCalibration_offset = 0.0;

// ==============================================================================
// 🌡️ DS18B20 SETUP
// ==============================================================================
OneWire oneWire(PIN_TEMP_DS);
DallasTemperature sensors(&oneWire);

void setup() {
  Serial.begin(9600);

  // Initialize DS18B20
  sensors.begin();
  Serial.print("Found ");
  Serial.print(sensors.getDeviceCount());
  Serial.println(" DS18B20 sensor(s).");

  // Initialize Relays
  pinMode(RELAY_ACID, OUTPUT);
  pinMode(RELAY_BASE, OUTPUT);
  pinMode(RELAY_COAGULANT, OUTPUT);
  digitalWrite(RELAY_ACID, HIGH);
  digitalWrite(RELAY_BASE, HIGH);
  digitalWrite(RELAY_COAGULANT, HIGH);

  // Connect to Wi-Fi
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected!");
  Serial.print("ESP32 IP Address: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {

    float phValue    = readPhSensor(PIN_PH);
    float turbidityV = readTurbiditySensor(PIN_TURBIDITY);
    float tempC      = readTemperatureSensor(); // ← no pin needed anymore

    Serial.println("--- Sensor Readings ---");
    Serial.printf("pH: %.2f | Turbidity: %.2fV | Temp: %.2f°C\n", phValue, turbidityV, tempC);

    StaticJsonDocument<200> doc;
    doc["ph"]        = phValue;
    doc["turbidity"] = turbidityV;
    doc["temp"]      = tempC;

    String jsonPayload;
    serializeJson(doc, jsonPayload);

    HTTPClient http;
    http.begin(serverUrl);
    http.addHeader("Content-Type", "application/json");

    int httpResponseCode = http.POST(jsonPayload);

    if (httpResponseCode > 0) {
      String responseStr = http.getString();
      Serial.print("Server Response: ");
      Serial.println(responseStr);

      StaticJsonDocument<300> responseDoc;
      DeserializationError error = deserializeJson(responseDoc, responseStr);

      if (!error) {
        int acid_pump      = responseDoc["pumps"]["acid_pump"];
        int base_pump      = responseDoc["pumps"]["base_pump"];
        int coagulant_pump = responseDoc["pumps"]["coagulant_pump"];

        digitalWrite(RELAY_ACID,      acid_pump      ? LOW : HIGH);
        digitalWrite(RELAY_BASE,      base_pump      ? LOW : HIGH);
        digitalWrite(RELAY_COAGULANT, coagulant_pump ? LOW : HIGH);

        Serial.printf("Pumps -> Acid:%d, Base:%d, Coagulant:%d\n",
                      acid_pump, base_pump, coagulant_pump);
      } else {
        Serial.println("Failed to parse JSON response");
      }
    } else {
      Serial.print("Error sending POST: ");
      Serial.println(httpResponseCode);
    }

    http.end();
  } else {
    Serial.println("WiFi Disconnected. Reconnecting...");
    WiFi.disconnect();
    WiFi.begin(ssid, password);
  }

  delay(3000);
}

// ==============================================================================
// 🧪 SENSOR FUNCTIONS
// ==============================================================================

float readPhSensor(int pin) {
  int analogValue = analogRead(pin);
  float voltage = analogValue * (3.3 / 4095.0);
  float ph = 3.3 * voltage + phCalibration_offset;
  if (ph < 0)  ph = 0;
  if (ph > 14) ph = 14;
  return ph;
}

float readTurbiditySensor(int pin) {
  int analogValue = analogRead(pin);
  float voltage = analogValue * (3.3 / 4095.0);
  return voltage;
}

// ✅ DS18B20 digital temperature reading
float readTemperatureSensor() {
  sensors.requestTemperatures();          // Send the command to get temperatures
  float tempC = sensors.getTempCByIndex(0); // Read first sensor on the bus

  if (tempC == DEVICE_DISCONNECTED_C) {
    Serial.println("⚠️ DS18B20 not found or disconnected!");
    return -127.0; // Standard error value for DS18B20
  }

  return tempC;
}