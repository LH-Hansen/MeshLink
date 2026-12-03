#include "EnvironmentalController.h"

void EnvironmentalController::begin()
{
    Serial.begin(115200);

    dht.begin();

    Wire.begin(SDA, SCL);

    bmpConnected = bmp.begin(0x76);

    Serial.println(bmpConnected
                       ? "BMP280 connected"
                       : "BMP280 not found");

    pinMode(LIGHT_PIN, INPUT);
    analogReadResolution(12);

    device.addCapability(
        "temperature", "Temperature",
        "number", "read", "°C");

    device.addCapability(
        "humidity", "Humidity",
        "number", "read", "%");

    device.addCapability(
        "pressure", "Pressure",
        "number", "read", "hPa");

    device.addCapability(
        "light", "Light",
        "number", "read", "raw");

    device.begin(
        WIFI_SSID,
        WIFI_PASSWORD,
        MQTT_USERNAME,
        MQTT_PASSWORD);
}

void EnvironmentalController::update()
{
    if (Serial.available())
    {
        String command = Serial.readStringUntil('\n');
        command.trim();

        if (command == "reset")
            device.factoryReset();
    }

    device.loop();

    if (!device.isOnline())
        return;

    unsigned long interval =
        max(device.getReportInterval(), 2000UL);

    if (millis() - lastReport >= interval)
    {
        lastReport = millis();

        JsonDocument data;

        float temperature = dht.readTemperature();
        float humidity = dht.readHumidity();

        if (!isnan(temperature))
            data["temperature"] = temperature;

        if (!isnan(humidity))
            data["humidity"] = humidity;

        if (bmpConnected)
            data["pressure"] = (int)roundf(bmp.readPressure() / 100.0f);

        data["light"] = 4095 - analogRead(LIGHT_PIN);

        if (device.publishTelemetry(data))
        {
            Serial.print("Telemetry sent: ");
            serializeJson(data, Serial);
            Serial.println();
        }
    }
}