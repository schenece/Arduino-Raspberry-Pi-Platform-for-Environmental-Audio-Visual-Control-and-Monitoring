// ================================================================
//  File: arduino.ino
//  Role: Top-level orchestration loop for the Metro M0 platform.
//
//  Responsibilities
//  ----------------
//  • Initialize subsystems: RTC (DS3231), SD logging, SystemManager (Speaker + Light).
//  • Provide a command-line interface over USB Serial via CommandInterface.
//  • In PRODUCTION (DEBUG_MODE = false): poll the RTC at a throttled cadence to gate the
//    top-level SystemManager FSM (ACTIVE/IDLE).
//  • In DEBUG (DEBUG_MODE = true): bypass RTC gating; allow manual control via commands.
//
//  Timing Notes (flicker-critical)
//  -------------------------------
//  • The AC dimmer needs microsecond-accurate firing relative to zero-cross.
//  • Do NOT introduce long blocking calls in loop(); heavy work must be rare and brief.
//  • Serial attach/detach checks are intentionally infrequent to avoid SD/RTC stalls.
//
//  Editing Guidelines
//  ------------------
//  • Do not add busy waits here. Keep this loop responsive.
//  • Any periodic I/O added here must be throttled (>= 1s) and edge-triggered when possible.
//  • Keep SD logging out of hot paths; log only on state edges.
// ================================================================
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
// If SystemManager reports no progress for SOFT_WATCHDOG_MS while in ACTIVE,
// we force a recovery to PRESYNC (with a cooldown to avoid rapid re-triggers).
static const unsigned long SOFT_WATCHDOG_MS = 30000UL;      // 30s without progress => recover
static const unsigned long RECOVERY_COOLDOWN_MS = 15000UL;  // avoid rapid re-triggers
static unsigned long lastRecoveryMs = 0;

void setup() {
  Serial.begin(115200);
  randomSeed(analogRead(A0));

  unsigned long serialWaitStart = millis();
  while (!Serial && millis() - serialWaitStart < 2000) {
    delay(10);  // Briefly yield while waiting up to 2s for a USB host (optional convenience only)
  }

  // Remember initial attachment state (used to detect edge transitions later)
  gSerialAttached = (bool)Serial;
  // Safety: if Serial is attached at boot, immediately enter DEBUG and silence outputs
  // Avoids unexpected light/sound if a human has the USB console open.
  if (gSerialAttached) {
    DEBUG_MODE = true;
    SystemManager::forceSystemState(SystemManager::IDLE);   // silence immediately
    SystemManager::releaseOverride();                       // do not latch override in DEBUG
    Serial.println("[Auto] Serial attached: entering DEBUG mode and forcing IDLE for safety.");
  }

  RtcScheduler::begin();         // initialize RTC

  SdStorage::begin();
  // Now that SD is ready, record the attach event once (edge event at boot only)
  if (gSerialAttached) {
    SdStorage::log("Human presence (Serial attached) -> DEBUG mode + IDLE", true);
  }

  SystemManager::begin();        // initializes Speaker/DFPlayer and Light

  // Load config now (safe to set volume), then compute and print active window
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

  // Print current debug flags for operator visibility
  Serial.println("[Debug Flags]");
  Serial.print("  DEBUG_MODE: "); Serial.println(DEBUG_MODE ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_SYSTEM: "); Serial.println(DEBUG_MODE_SYSTEM ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_SPEAKER: "); Serial.println(DEBUG_MODE_SPEAKER ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_LIGHT: "); Serial.println(DEBUG_MODE_LIGHT ? "ON" : "OFF");
  Serial.print("  DEBUG_MODE_RTC: "); Serial.println(DEBUG_MODE_RTC ? "ON" : "OFF");

  // One-time observer banner for current states (helps correlate logs with runtime)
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
  // Service CLI input without blocking; all commands are parsed here.
  // NOTE: This runs every loop; command execution must avoid long blocking I/O.
  CommandInterface::handleSerial();

  // --- Auto switch to DEBUG when a human attaches Serial via USB (debounced) ---
  // Purpose: detect human attachment and switch to a safe, quiet DEBUG lobby.
  // Cadence: intentionally slow (10s) to avoid heavy SD/RTC work in the hot loop.
  // On edges we log to SD; SD + RTC can occasionally stall ~100ms, so we keep
  // detection infrequent and outside of light-critical timing.
  static unsigned long lastSerialCheckMs = 0;
  if (millis() - lastSerialCheckMs > 10000) {
    lastSerialCheckMs = millis();
    bool serialNow = (bool)Serial;
    if (serialNow && !gSerialAttached) {
      // Serial just attached -> enter debug mode and silence outputs (safety)
      DEBUG_MODE = true;
      SystemManager::forceSystemState(SystemManager::IDLE);   // silence immediately
      SystemManager::releaseOverride();                       // avoid latching IDLE override
      SdStorage::log("Human presence (Serial attached) -> DEBUG mode + IDLE", true);
      Serial.println("[Auto] Serial attached: entering DEBUG mode and forcing IDLE for safety.");
      gSerialAttached = true;
    } else if (!serialNow && gSerialAttached) {
      // Serial just detached -> note and continue in current mode (no state change)
      SdStorage::log("Serial detached", true);
      gSerialAttached = false;
    }
  }

  // Always service low-level controllers so manual commands (next/prev, tuning)
  // work even when the top-level SystemManager FSM is gated by RTC.
  Speaker::updateSpeakerState();
  Light::updateLightState();

  // --- Mode-aware activity signal + production RTC edge handling ---
  // In PRODUCTION: poll RTC at a coarse cadence and cache the active-window state.
  //   • cachedRtcActive provides a stable gate between polls (FSM continues smoothly).
  //   • Edge detection triggers SystemManager exactly once on window transitions.
  // In DEBUG: RTC is ignored; manual overrides/commands drive behavior.
  static bool lastActive = false;             // persists across loop iterations (production only)
  static bool cachedRtcActive = false;        // reuse between polls
  static unsigned long lastRtcCheckMs = 0;    // throttle RTC queries
  const unsigned long RTC_CHECK_INTERVAL_MS = 1000;  // 1s cadence reduces I2C traffic & jitter

  bool rtcActive = false;                     // valid only when !DEBUG_MODE

  if (!DEBUG_MODE) {
    unsigned long nowMs = millis();
    if (nowMs - lastRtcCheckMs >= RTC_CHECK_INTERVAL_MS) {
      lastRtcCheckMs = nowMs;

      DateTime now = RtcScheduler::rtc.now();
      RtcScheduler::ActiveWindow aw = RtcScheduler::getActiveWindow(now);
      cachedRtcActive = RtcScheduler::isActiveWindow(aw, now);

      // Edge detection — trigger exactly once per transition (no retrigger spam)
      if (cachedRtcActive && !lastActive) {
        SystemManager::forceSystemState(SystemManager::PRESYNC);
        SdStorage::log("System -> ACTIVE", true);
        Serial.println("[RTC] Rising edge -> ACTIVE (PRESYNC)");
      } else if (!cachedRtcActive && lastActive) {
        SystemManager::forceSystemState(SystemManager::IDLE);
        // SdStorage::log("System -> IDLE", true);
        Serial.println("[RTC] Falling edge -> IDLE");
      }
      lastActive = cachedRtcActive;
    }

    // Use the cached value between polls so runSignal remains valid every loop
    rtcActive = cachedRtcActive;
  }

  // Single source of truth for whether the FSM should advance this loop.
  // - In debug: only when manual override is enabled.
  // - In production: when RTC says active, or a manual override is enabled.
  bool runSignal = SystemManager::manualOverrideEnabled || (!DEBUG_MODE && rtcActive);
  if (runSignal) {
    SystemManager::updateSystemState();
  }

  // --- Software watchdog: production + active window only ---
  // If the controllers/FSM stop reporting progress, force a controlled re-entry
  // to PRESYNC to realign outputs. Cooldown prevents thrashing.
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

  // No sleep here: even small fixed delays can drift relative to 8.33 ms half-cycles.
  // If yielding is ever needed, keep it << 8 ms and avoid doing it near ZC-sensitive code.
  // delay(0);
}