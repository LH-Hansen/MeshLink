#include <Arduino.h>
#include "controller/alarmController.h"

AlarmController alarmController;

void setup()
{
    alarmController.begin();
}

void loop()
{
    alarmController.update();
}