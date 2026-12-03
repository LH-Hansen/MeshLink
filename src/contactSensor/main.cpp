#include "controller/contactController.h"

ContactController controller;

void setup()
{
    controller.begin();
}

void loop()
{
    controller.update();
}