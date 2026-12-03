#pragma once

#include <Arduino.h>
#include <MeshLink.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_BMP280.h>
#include "config.h"

class EnvironmentalController
{
public:
    void begin();
    void update();

private:
    MeshLink device{"ENV-01", "sensor", "1.1.0"};

    static constexpr int DHT_PIN = D8;
    static constexpr int LIGHT_PIN = A2;

    DHT dht{DHT_PIN, DHT11};
    Adafruit_BMP280 bmp;

    bool bmpConnected = false;

    unsigned long lastReport = 0;
};