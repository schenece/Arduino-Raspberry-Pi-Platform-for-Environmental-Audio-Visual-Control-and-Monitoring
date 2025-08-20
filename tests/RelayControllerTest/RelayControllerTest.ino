#include "RelayController.h"

void setup() {
  RelayController::begin();
  delay(1000);
  RelayController::turnOn();
  delay(2000);
  RelayController::turnOff();
}

void loop() {}