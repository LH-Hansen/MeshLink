#include "AlarmController.h"

void AlarmController::begin()
{
    Serial.begin(115200);

    pinMode(LED1_PIN, OUTPUT);
    pinMode(LED2_PIN, OUTPUT);
    pinMode(BUZZER_PIN, OUTPUT);

    digitalWrite(LED1_PIN, LOW);
    digitalWrite(LED2_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);

    device.addCapability(
        "buzzer",
        "Buzzer",
        "boolean",
        "read_write");

    device.onCommand(
        [this](const String& key, JsonVariantConst value)
        {
            return handleCommand(key, value);
        });

    device.begin(
        WIFI_SSID,
        WIFI_PASSWORD,
        MQTT_USERNAME,
        MQTT_PASSWORD);

    reportState();
}

void AlarmController::update()
{
    if (Serial.available())
    {
        String command = Serial.readStringUntil('\n');
        command.trim();

        if (command == "reset")
            device.factoryReset();
    }

    device.loop();

    updateAlarm();
}

void AlarmController::updateAlarm()
{
    if (!buzzer)
        return;

    unsigned long now = millis();

    if (now - lastBlink >= BLINK_INTERVAL)
    {
        lastBlink = now;
        ledState = !ledState;

        digitalWrite(LED1_PIN, ledState ? HIGH : LOW);
        digitalWrite(LED2_PIN, ledState ? LOW : HIGH);

        tone(BUZZER_PIN, 2000, BEEP_DURATION);
    }
}

void AlarmController::reportState()
{
    JsonDocument state;

    state["buzzer"] = buzzer;

    device.publishState(state);
}

bool AlarmController::handleCommand(
    const String& key,
    JsonVariantConst value)
{
    if (key != "buzzer" || !value.is<bool>())
        return false;

    bool requested = value.as<bool>();

    if (requested == buzzer)
        return true;

    buzzer = requested;

    if (buzzer)
    {
        ledState = true;
        lastBlink = millis();

        digitalWrite(LED1_PIN, HIGH);
        digitalWrite(LED2_PIN, LOW);

        tone(BUZZER_PIN, 2000, BEEP_DURATION);
    }
    else
    {
        digitalWrite(LED1_PIN, LOW);
        digitalWrite(LED2_PIN, LOW);

        noTone(BUZZER_PIN);
    }

    Serial.println(buzzer
        ? "ALARM ON"
        : "ALARM OFF");

    reportState();

    return true;
}