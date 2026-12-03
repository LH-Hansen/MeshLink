#include <Arduino.h>
#include "controller/EnvironmentalController.h"

EnvironmentalController controller;


void setup() {
  controller.begin();
}

void loop() {
  controller.update();
}
