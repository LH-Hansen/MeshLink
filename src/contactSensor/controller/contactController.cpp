#include "ContactController.h"

void ContactController::begin()
{
    Serial.begin(115200);

    pinMode(BUTTON_PIN, INPUT_PULLUP);

    pressed = digitalRead(BUTTON_PIN) == LOW;
    lastReading = pressed;

    device.addCapability(
        "pressed",
        "Button pressed",
        "boolean",
        "read");

    device.begin(
        WIFI_SSID,
        WIFI_PASSWORD,
        MQTT_USERNAME,
        MQTT_PASSWORD);

    reportState();
}

void ContactController::update()
{
    if (Serial.available())
    {
        String command = Serial.readStringUntil('\n');
        command.trim();

        if (command == "reset")
            device.factoryReset();
    }

    device.loop();

    bool reading = digitalRead(BUTTON_PIN) == LOW;

    // Detect physical input change
    if (reading != lastReading)
    {
        lastReading = reading;
        lastChange = millis();
    }

    // Accept stable input after debounce interval
    if (millis() - lastChange >= DEBOUNCE_INTERVAL &&
        reading != pressed)
    {
        pressed = reading;
        reportState();
    }
}

void ContactController::reportState()
{
    JsonDocument state;

    state["pressed"] = pressed;

    device.publishState(state);

    Serial.println(pressed
        ? "BUTTON PRESSED"
        : "BUTTON RELEASED");
}