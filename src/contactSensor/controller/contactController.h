#pragma once

#include <Arduino.h>
#include <MeshLink.h>
#include "config.h"

class ContactController
{
public:
    void begin();
    void update();

private:
    MeshLink device{"CONTACT-01", "sensor", "1.0.0"};

    static constexpr int BUTTON_PIN = D3;
    static constexpr unsigned long DEBOUNCE_INTERVAL = 50;

    bool pressed = false;
    bool lastReading = false;

    unsigned long lastChange = 0;

    void reportState();
};