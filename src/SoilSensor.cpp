#include <Arduino.h>
#include "SoilSensor.h"

const int AirValue = 3000;
const int WaterValue = 1200;
const int SensorPin = 34;

void initSoil() {
  pinMode(SensorPin, INPUT);
}

void readSoil(int &rawValue, int &percent) {
  int sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead(SensorPin);
    delay(5);
  }

  rawValue = sum / 10;

  percent = map(rawValue, AirValue, WaterValue, 0, 100);

  if (percent > 100) percent = 100;
  if (percent < 0) percent = 0;
}