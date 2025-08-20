#include "SystemManager.h"
#include "debug_utils.h"

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);

  // === Boot Status Check ===
  SystemStatus status = SystemManager::begin();

  Serial.println("===== SystemManager::loop() Test Starting =====");
  Serial.print("Initial Recovered State: ");
  Serial.println(status.recoveredState == SystemState::ACTIVE ? "ACTIVE" : "IDLE");

  Serial.print("RTC Time: ");
  Serial.println(status.currentTime.timestamp());

  Serial.print("Window: ");
  Serial.print(status.activeWindow.start.timestamp());
  Serial.print(" → ");
  Serial.println(status.activeWindow.end.timestamp());

  Serial.println("===============================================");

  // === Force manual override for 10 seconds ===
  SystemManager::suppressRTCFor(10000);  // 🆕 Suppress RTC influence for 10s
  bool changed = SystemManager::setState(SystemState::ACTIVE);  // 🆕 Force ACTIVE
  Serial.print("[Test] Manual override to ACTIVE. Changed? ");
  Serial.println(changed ? "✅" : "⏩ (Already ACTIVE)");
}

void loop() {
  SystemManager::loop();
  SystemManager::heartbeat();
}