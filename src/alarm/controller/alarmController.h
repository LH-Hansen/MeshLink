#pragma once

#include <Arduino.h>
#include <MeshLink.h>
#include "config.h"

class AlarmController
{
public:
    void begin();
    void update();

private:
    MeshLink device{"ALARM-01", "actuator", "1.1.0"};

    static constexpr int LED1_PIN = D3;
    static constexpr int LED2_PIN = D4;
    static constexpr int BUZZER_PIN = D2;

    static constexpr unsigned long BLINK_INTERVAL = 500;
    static constexpr unsigned long BEEP_DURATION = 100;

    bool buzzer = false;
    bool ledState = false;

    unsigned long lastBlink = 0;

    void updateAlarm();
    void reportState();

    bool handleCommand(
        const String& key,
        JsonVariantConst value);
};