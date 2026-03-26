#include <Arduino.h>
#include <Wire.h>
#include <BH1750.h>
#include "LightSensor.h"

BH1750 lightMeter;

void initLight() {
  Wire.begin();
  lightMeter.begin();
}

float readLight() {
  return lightMeter.readLightLevel();
}