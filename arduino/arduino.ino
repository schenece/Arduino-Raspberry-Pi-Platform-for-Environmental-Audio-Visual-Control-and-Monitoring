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

// --- Software Watchdog (production only) ---
static const unsigned long SOFT_WATCHDOG_MS = 30000UL;      // 30s without progress => recover
static const unsigned long RECOVERY_COOLDOWN_MS = 15000UL;  // avoid rapid re-triggers
static unsigned long lastRecoveryMs = 0;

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
    SystemManager::forceSystemState(SystemManager::IDLE);   // silence immediately
    SystemManager::releaseOverride();                       // do not latch override in DEBUG
    Serial.println("[Auto] Serial attached: entering DEBUG mode and forcing IDLE for safety.");
  }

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

    // Print current debug flags
  Serial.println("[Debug Flags]");
  Serial.print("  DEBUG_MODE: "); Serial.println(DEBUG_MODE ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_SYSTEM: "); Serial.println(DEBUG_MODE_SYSTEM ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_SPEAKER: "); Serial.println(DEBUG_MODE_SPEAKER ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_LIGHT: "); Serial.println(DEBUG_MODE_LIGHT ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_RTC: "); Serial.println(DEBUG_MODE_RTC ? "ON" : "OFF");

  // One-time observer banner for production + Serial attached
  Serial.print("[State] sys=");
  Serial.print(SystemManager::stateToString(SystemManager::currentState));
  Serial.print(" spk=");
  Serial.print(Speaker::speakerStateToString(Speaker::currentState));
  Serial.print(" light=");
  Serial.print(Light::lightStateToString(Light::currentState));
  Serial.print(" active=");
  Serial.println(active ? "Y" : "N");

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
      SystemManager::forceSystemState(SystemManager::IDLE);   // silence immediately
      SystemManager::releaseOverride();                       // avoid latching IDLE override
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

  // --- Mode-aware activity signal + production RTC edge handling ---
  // We only consult the RTC in production. In debug, RTC is ignored and
  // the system runs solely when a manual override is enabled.
  static bool lastActive = false;     // persists across loop iterations (production only)
  bool rtcActive = false;             // valid only when !DEBUG_MODE

  if (!DEBUG_MODE) {
    DateTime now = RtcScheduler::rtc.now();
    RtcScheduler::ActiveWindow aw = RtcScheduler::getActiveWindow(now);
    rtcActive = RtcScheduler::isActiveWindow(aw, now);

    // Edge detection (mirrors Pi pulse behavior)
    if (rtcActive && !lastActive) {
      SystemManager::forceSystemState(SystemManager::PRESYNC);
      SdStorage::log("System -> ACTIVE", true);
      Serial.println("[RTC] Rising edge -> ACTIVE (PRESYNC)");
    } else if (!rtcActive && lastActive) {
      SystemManager::forceSystemState(SystemManager::IDLE);
      SdStorage::log("System -> IDLE", true);
      Serial.println("[RTC] Falling edge -> IDLE");
    }
    lastActive = rtcActive;
  }

  // Single source of truth for whether the FSM should advance this loop.
  // - In debug: only when manual override is enabled.
  // - In production: when RTC says active, or a manual override is enabled.
  bool runSignal = SystemManager::manualOverrideEnabled || (!DEBUG_MODE && rtcActive);
  if (runSignal) {
    SystemManager::updateSystemState();
  }

  // --- Software watchdog: production + active window only ---
  if (!DEBUG_MODE && rtcActive) {
    unsigned long nowMs = millis();
    if ((nowMs - SystemManager::lastProgressMs) > SOFT_WATCHDOG_MS &&
        (nowMs - lastRecoveryMs) > RECOVERY_COOLDOWN_MS) {
      SdStorage::log("Watchdog: no progress; forcing PRESYNC", true);
      Serial.println("[Watchdog] No progress -> forcing PRESYNC");
      SystemManager::forceSystemState(SystemManager::PRESYNC);
      lastRecoveryMs = nowMs;
    }
  }

  delay(10);
}