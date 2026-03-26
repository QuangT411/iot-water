#include <Arduino.h>
#include "DHTSensor.h"
#include "SoilSensor.h"
#include "LightSensor.h"

void setup() {
  Serial.begin(115200);

  initDHT();
  initSoil();
  initLight();

  Serial.println("System start...");
}

void loop() {
  float t, h;
  int soilRaw, soilPercent;
  float lux;

  lux = readLight();

  readSoil(soilRaw, soilPercent);

  bool dht_ok = readDHT(t, h);

  // ===== In dữ liệu =====
  Serial.print("Light: ");
  if (lux < 0) {   // nếu BH1750 lỗi thường trả về -1
    Serial.print("ERROR");
  } else {
    Serial.print(lux);
    Serial.print(" lx");
  }

  Serial.print(" | Soil Raw: ");
  Serial.print(soilRaw);

  Serial.print(" | Soil: ");
  Serial.print(soilPercent);
  Serial.print(" %");

  if (dht_ok) {
    Serial.print(" | Temp: ");
    Serial.print(t);
    Serial.print(" °C");

    Serial.print(" | Humidity: ");
    Serial.print(h);
    Serial.print(" %");
  } else {
    Serial.print(" | Temp: ERROR");
    Serial.print(" | Humidity: ERROR");
  }

  Serial.println();
  Serial.println("----------------------");

  delay(2000);
}