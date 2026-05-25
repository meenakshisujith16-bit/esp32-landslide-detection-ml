#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include "DHT.h"
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

// ==================== WiFi ====================
const char* WIFI_SSID = "MEENSITSYSPIDEY";
const char* WIFI_PASS = "9X4?488s";
const char* SERVER_URL = "http://10.116.126.198:5000/predict";

// ==================== Pins ====================
#define RAIN_PIN 32
#define FLOOD_PIN 33
#define VIB_PIN 25
#define MOIST_PIN 34
#define EMERGENCY_PIN 27
#define BUZZER_PIN 26

// ===== DHT11 =====
#define DHT_PIN 14
#define DHT_TYPE DHT11
DHT dht(DHT_PIN, DHT_TYPE);

// ===== MPU6050 =====
Adafruit_MPU6050 mpu;

// ===== MPU6050 values =====
float ax = 0, ay = 0, az = 0;
float gx = 0, gy = 0, gz = 0;

// ==================== Buzzer Blink ====================
void blinkBuzzer(int times, int delayMs) {
  for (int i = 0; i < times; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(delayMs);
    digitalWrite(BUZZER_PIN, LOW);
    delay(delayMs);
  }
}

// ==================== Initialize MPU6050 ====================
bool initializeMPU6050() {
  Serial.println("Initializing MPU6050...");
  
  if (!mpu.begin()) {
    Serial.println("Failed to find MPU6050 chip!");
    return false;
  }
  
  Serial.println("MPU6050 Found!");
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  
  return true;
}

// ==================== Read MPU6050 Data ====================
void readMPU6050() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  ax = a.acceleration.x;
  ay = a.acceleration.y;
  az = a.acceleration.z;
  gx = g.gyro.x;
  gy = g.gyro.y;
  gz = g.gyro.z;
}

void setup() {
  Serial.begin(115200);

  pinMode(RAIN_PIN, INPUT);
  pinMode(FLOOD_PIN, INPUT);
  pinMode(VIB_PIN, INPUT);
  pinMode(MOIST_PIN, INPUT);
  pinMode(EMERGENCY_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);

  dht.begin();
  initializeMPU6050();

  // ==================== WiFi Connect ====================
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.println("Connecting to WiFi...");
    delay(1000);
  }

  Serial.println("WiFi Connected!");
}

void loop() {

  // ==================== Read MPU ====================
  readMPU6050();

  // ==================== Read Other Sensors ====================
  int rain = digitalRead(RAIN_PIN);
  int flood = digitalRead(FLOOD_PIN);

  // Corrected vibration logic
  int rawVib = digitalRead(VIB_PIN);
  int vibration = (rawVib == 1) ? 0 : 1;  // <--- FIXED

  int moisture = analogRead(MOIST_PIN);
  int emergency = (digitalRead(EMERGENCY_PIN) == LOW) ? 1 : 0;

  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();

  if (isnan(humidity)) humidity = 0;
  if (isnan(temperature)) temperature = 0;

  // Emergency buzzer
  if (emergency == 1) {
    blinkBuzzer(4, 150);
  }

  // ==================== Create JSON ====================
  String jsonData = "{";
  jsonData += "\"ax\":" + String(ax, 2) + ",";
  jsonData += "\"ay\":" + String(ay, 2) + ",";
  jsonData += "\"az\":" + String(az, 2) + ",";
  jsonData += "\"gx\":" + String(gx, 2) + ",";
  jsonData += "\"gy\":" + String(gy, 2) + ",";
  jsonData += "\"gz\":" + String(gz, 2) + ",";
  jsonData += "\"vibration\":" + String(vibration) + ",";
  jsonData += "\"moisture\":" + String(moisture) + ",";
  jsonData += "\"rain\":" + String(rain) + ",";
  jsonData += "\"flood\":" + String(flood) + ",";
  jsonData += "\"emergency\":" + String(emergency) + ",";
  jsonData += "\"temperature\":\"" + String(temperature, 1) + "\",";
  jsonData += "\"humidity\":\"" + String(humidity, 1) + "\"";
  jsonData += "}";

  Serial.println("Sending JSON:");
  Serial.println(jsonData);

  // ==================== Send to Flask ====================
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(SERVER_URL);
    http.addHeader("Content-Type", "application/json");

    int response = http.POST(jsonData);

    if (response > 0) {
      Serial.println("Server Response: " + http.getString());
    } else {
      Serial.println("Send Failed!");
    }

    http.end();
  }

  delay(500);
}
