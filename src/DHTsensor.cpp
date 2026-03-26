#include <Arduino.h>
#include "DHTSensor.h"
#include "DHT.h"

#define DHTPIN 4
#define DHTTYPE DHT22

DHT dht(DHTPIN, DHTTYPE);

void initDHT() {
  dht.begin();
}

bool readDHT(float &t, float &h) {
  h = dht.readHumidity();
  t = dht.readTemperature();

  if (isnan(h) || isnan(t)) {
    return false;
  }
  return true;
}