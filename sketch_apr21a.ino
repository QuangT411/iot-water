#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <FirebaseESP32.h>
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>

#include <BH1750.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <time.h>

// ===================== WIFI & FIREBASE =====================
#define WIFI_SSID "TANG_4"
#define WIFI_PASSWORD "88888888"

#define API_KEY "AIzaSyD5uCIlPlwSyn_gy0rDeu6o62ts7JnWY38"
#define DATABASE_URL "https://precise-irrigation-6c076-default-rtdb.firebaseio.com/"
#define USER_EMAIL "nono05to@gmail.com"
#define USER_PASSWORD "Tmq12052k4"

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

unsigned long lastSend = 0;

// ===================== NTP TIME =====================
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 7 * 3600;   // GMT+7 Vietnam
const int daylightOffset_sec = 0;

// ===================== BME280 =====================
Adafruit_BME280 bme;

// ===================== BH1750 =====================
BH1750 lightMeter;

// ===================== SOIL SENSOR =====================
const int AirValue = 3000;
const int WaterValue = 1200;
const int SensorPin = 34;

int soilMoistureValue = 0;
int soilmoisturepercent = 0;

// ===================== RELAY / PUMP =====================
#define RELAY_PIN 26

void pumpON() {
  digitalWrite(RELAY_PIN, LOW);
}

void pumpOFF() {
  digitalWrite(RELAY_PIN, HIGH);
}

// ===================== FLOW SENSOR =====================
const int FLOW_PIN = 27;
const float CALIBRATION_FACTOR = 98.0;

volatile unsigned long pulseCount = 0;

unsigned long lastMeasureMs = 0;
unsigned long totalPulseCount = 0;

float flowRateLMin = 0.0;
float totalVolumeL = 0.0;

void IRAM_ATTR flowISR() {
  pulseCount++;
}

// ===================== INIT I2C =====================
void initI2C() {
  Wire.begin(21, 22);
}

// ===================== GET TIME STRING =====================
String getDateTimeString() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "NTP_FAIL";
  }

  char buffer[30];
  strftime(buffer, sizeof(buffer), "%d-%m-%Y %H:%M:%S", &timeinfo);
  return String(buffer);
}

// ===================== INIT BH1750 =====================
void initLight() {
  if (!lightMeter.begin()) {
    Serial.println("BH1750 not found!");
  } else {
    Serial.println("BH1750 OK!");
  }
}

float readLight() {
  return lightMeter.readLightLevel();
}

// ===================== INIT BME280 =====================
void initBME280() {
  bool status = bme.begin(0x76);
  if (!status) {
    Serial.println("Could not find BME280 sensor, check wiring!");
  } else {
    Serial.println("BME280 OK!");
  }
}

// ===================== WIFI INIT =====================
void initWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
}

// ===================== FIREBASE INIT =====================
void initFirebase() {
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;

  config.token_status_callback = tokenStatusCallback;

  Firebase.begin(&config, &auth);
  Firebase.reconnectNetwork(true);

  fbdo.setBSSLBufferSize(4096, 1024);

  Serial.println("Firebase connected!");
}

void setup() {
  Serial.begin(115200);
  Serial.println("System start...");

  // Relay setup
  pinMode(RELAY_PIN, OUTPUT);
  pumpOFF();

  // Flow sensor setup
  pinMode(FLOW_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(FLOW_PIN), flowISR, RISING);
  lastMeasureMs = millis();

  // I2C init
  initI2C();

  // Sensor init
  initLight();
  initBME280();

  initWiFi();

  // NTP time init
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.println("Getting NTP time...");
  delay(2000);
  Serial.println("Time: " + getDateTimeString());

  initFirebase();
}

void loop() {

  // ===================== TEST RELAY (ON 10s / OFF 10s) =====================
  pumpON();
  Serial.println("Relay ON");
  delay(10000);

  pumpOFF();
  Serial.println("Relay OFF");
  delay(10000);

  // ===================== FLOW SENSOR CALC (mỗi 1 giây) =====================
  const unsigned long sampleWindowMs = 1000;

  if (millis() - lastMeasureMs >= sampleWindowMs) {

    unsigned long currentMs = millis();
    unsigned long elapsedMs = currentMs - lastMeasureMs;
    lastMeasureMs = currentMs;

    noInterrupts();
    unsigned long pulses = pulseCount;
    pulseCount = 0;
    interrupts();

    totalPulseCount += pulses;

    float elapsedSeconds = elapsedMs / 1000.0;
    float frequencyHz = pulses / elapsedSeconds;

    flowRateLMin = frequencyHz / CALIBRATION_FACTOR;

    float volumeThisWindowL = (float)pulses / (CALIBRATION_FACTOR * 60.0);
    totalVolumeL += volumeThisWindowL;

    Serial.print("FLOW Pulses: ");
    Serial.print(pulses);
    Serial.print(" | Q(L/min): ");
    Serial.print(flowRateLMin, 3);
    Serial.print(" | Total(L): ");
    Serial.println(totalVolumeL, 4);
  }

  // ===================== READ SOIL (FILTER) =====================
  int sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead(SensorPin);
    delay(5);
  }
  soilMoistureValue = sum / 10;

  soilmoisturepercent = map(soilMoistureValue, AirValue, WaterValue, 0, 100);
  if (soilmoisturepercent > 100) soilmoisturepercent = 100;
  if (soilmoisturepercent < 0) soilmoisturepercent = 0;

  // ===================== READ BME280 =====================
  float t = bme.readTemperature();
  float h = bme.readHumidity();

  // ===================== READ LIGHT =====================
  float lux = readLight();

  if (isnan(t) || isnan(h)) {
    Serial.println("Failed to read from BME280!");
    delay(2000);
    return;
  }

  // ===================== SERIAL PRINT =====================
  Serial.print("Soil Raw: ");
  Serial.print(soilMoistureValue);
  Serial.print(" | Soil: ");
  Serial.print(soilmoisturepercent);
  Serial.print(" %");

  Serial.print(" | Temp: ");
  Serial.print(t);
  Serial.print(" °C");

  Serial.print(" | Humidity: ");
  Serial.print(h);
  Serial.print(" %");

  Serial.print(" | Light: ");
  Serial.print(lux);
  Serial.print(" lux");

  Serial.print(" | Flow: ");
  Serial.print(flowRateLMin, 3);
  Serial.print(" L/min");

  Serial.print(" | Total: ");
  Serial.print(totalVolumeL, 3);
  Serial.println(" L");

  Serial.println("----------------------");

  // ===================== SEND FIREBASE EACH 60s =====================
  if (millis() - lastSend > 60000 || lastSend == 0) {
    lastSend = millis();

    String timestampStr = getDateTimeString();

    // dùng epoch để làm key path (không bị trùng, không lỗi ký tự)
    String path = "/He_thong_tuoi/sensors/data/" + String(time(nullptr));

    bool ok = true;
    ok &= Firebase.setFloat(fbdo, path + "/temperature", t);
    ok &= Firebase.setFloat(fbdo, path + "/humidity", h);
    ok &= Firebase.setInt(fbdo, path + "/soil_percent", soilmoisturepercent);
    ok &= Firebase.setFloat(fbdo, path + "/light_lux", lux);

    ok &= Firebase.setFloat(fbdo, path + "/flow_L_min", flowRateLMin);
    ok &= Firebase.setFloat(fbdo, path + "/total_volume_L", totalVolumeL);

    ok &= Firebase.setString(fbdo, path + "/timestamp", timestampStr);

    if (ok) {
      Serial.println("Firebase gửi thành công!");
      Serial.println("Path: " + path);
      Serial.println("Time: " + timestampStr);
    } else {
      Serial.println("Firebase gửi lỗi: " + fbdo.errorReason());
    }
  }
}