#include <Arduino.h>
#include <Wire.h>
#include "RtcScheduler.h"
#include "SystemManager.h"
#include "CommandInterface.h"
#include "SpeakerController.h"
#include "LightController.h"
#include "SdStorage.h"

RtcScheduler::ActiveWindow window;

// Tracks whether a USB serial connection is currently attached
static bool gSerialAttached = false;

void setup() {
  Serial.begin(115200);
  randomSeed(analogRead(A0));

  unsigned long serialWaitStart = millis();
  while (!Serial && millis() - serialWaitStart < 2000) {
    delay(10);  // Wait for serial for 2 seconds max
  }

  // Remember initial attachment state
  gSerialAttached = (bool)Serial;
  // Safety: if Serial is already attached at boot, immediately enter DEBUG and silence outputs
  if (gSerialAttached) {
    DEBUG_MODE = true;
    SystemManager::forceSystemState(SystemManager::IDLE);
    Serial.println("[Auto] Serial attached: entering DEBUG mode and forcing IDLE for safety.");
  }

  // Print current debug flags
  Serial.println("[Debug Flags]");
  Serial.print("  DEBUG_MODE: "); Serial.println(DEBUG_MODE ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_SYSTEM: "); Serial.println(DEBUG_MODE_SYSTEM ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_SPEAKER: "); Serial.println(DEBUG_MODE_SPEAKER ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_LIGHT: "); Serial.println(DEBUG_MODE_LIGHT ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_RTC: "); Serial.println(DEBUG_MODE_RTC ? "ON" : "OFF");

  RtcScheduler::begin();         // initialize RTC

  SdStorage::begin();
  // Now that SD is ready, record the attach event once
  if (gSerialAttached) {
    SdStorage::log("Human presence (Serial attached) -> DEBUG mode + IDLE", true);
  }

  SystemManager::begin();        // initializes Speaker/DFPlayer and Light

  // Load config now (safe to set volume), then compute active window
  SdStorage::loadConfigFromSD();

  DateTime now = RtcScheduler::rtc.now();
  window = RtcScheduler::getActiveWindow(now);
  bool active = RtcScheduler::isActiveWindow(window, now);

  Serial.print("[RTC] Active window: ");
  Serial.print(window.start.timestamp());
  Serial.print(" → ");
  Serial.println(window.end.timestamp());
  Serial.print("[RTC] isActiveWindow(now)? ");
  Serial.println(active ? "YES" : "NO");

  CommandInterface::begin();
}

void loop() {
  CommandInterface::handleSerial();

  // --- Auto switch to DEBUG when a human attaches Serial via USB (debounced) ---
  static unsigned long lastSerialCheckMs = 0;
  if (millis() - lastSerialCheckMs > 100) {
    lastSerialCheckMs = millis();
    bool serialNow = (bool)Serial;
    if (serialNow && !gSerialAttached) {
      // Serial just attached -> enter debug mode and silence outputs
      DEBUG_MODE = true;
      SystemManager::forceSystemState(SystemManager::IDLE);
      SdStorage::log("Human presence (Serial attached) -> DEBUG mode + IDLE", true);
      Serial.println("[Auto] Serial attached: entering DEBUG mode and forcing IDLE for safety.");
      gSerialAttached = true;
    } else if (!serialNow && gSerialAttached) {
      // Serial just detached -> note and continue in current mode
      SdStorage::log("Serial detached", true);
      gSerialAttached = false;
    }
  }

  // Always service low-level controllers so manual commands like next/prev work outside the active window
  Speaker::updateSpeakerState();
  Light::updateLightState();

  DateTime now = RtcScheduler::rtc.now();
  RtcScheduler::ActiveWindow window = RtcScheduler::getActiveWindow(now);

  // --- RTC active window edge detection (mirrors Pi pulse behavior) ---
  bool active = RtcScheduler::isActiveWindow(window, now);
  static bool lastActive = false;  // persists across loop iterations

  // In production, kick the SystemManager when the window edge changes
  if (!DEBUG_MODE) {
    if (active && !lastActive) {
      // Rising edge: entering active window → start a cycle
      SystemManager::forceSystemState(SystemManager::PRESYNC);
      SdStorage::log("System -> ACTIVE", true);
    } else if (!active && lastActive) {
      // Falling edge: leaving active window → ensure we go idle
      SystemManager::forceSystemState(SystemManager::IDLE);
      SdStorage::log("System -> IDLE", true);
    }
  }
  lastActive = active;

  // --- Should the system run? (original gating logic) ---
  bool shouldRun = false;
  if (DEBUG_MODE) {
    // In debug mode, ignore RTC; only run when manually overridden.
    shouldRun = SystemManager::manualOverrideEnabled;
  } else {
    // In production, run during active window or when manually overridden.
    shouldRun = SystemManager::manualOverrideEnabled || active;
  }

  if (shouldRun) {
    SystemManager::updateSystemState();
  }

  delay(10);
}