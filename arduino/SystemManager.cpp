#define systemPrint(x)   if (DEBUG_MODE && DEBUG_MODE_SYSTEM) debugPrint(x)
#define systemPrintln(x) if (DEBUG_MODE && DEBUG_MODE_SYSTEM) debugPrintln(x)

#include <Arduino.h>

#include "LightPattern.h"
#include "DelayPattern.h"

#include "SpeakerController.h"
#include "SystemManager.h"
#include "common_utils.h"
#include "Config.h"

namespace SystemManager {

  void enterState(SystemState& current, SystemState& prev, SystemState next) {
    if (current != next) {
        prev = current;
        current = next;
        lastProgressMs = millis();
        Serial.print("[System] Entering state: ");
        Serial.println(stateToString(next));
    }
  }

  const char* stateToString(SystemState state) {
    switch(state) {
        case IDLE: return "IDLE";
        case PRESYNC: return "PRESYNC";
        case SYNC: return "SYNC";
        case EXITSYNC: return "EXITSYNC";
        case PREDELAY: return "PREDELAY";
        case DELAY: return "DELAY";
        case EXITDELAY: return "EXITDELAY";
        default: return "UNKNOWN";
    }
  }

  static int nextTrack = 1;

  SystemState currentState = IDLE;
  SystemState prevState = IDLE;

  unsigned long delayStart = 0;
  unsigned long currentDelay = 0;
  int currentDelayIdx = -1; // remembers which DELAYS[] index was selected (for visibility)
  unsigned long lastProgressMs = 0;   // SW watchdog heartbeat (millis)

  bool manualOverrideEnabled = false;
  static bool hasOverrideTakenEffect = false;
  SystemState overrideState = IDLE; 

  static bool gDelayEnabled = true; // default ON for production
  bool isDelayEnabled() { return gDelayEnabled; }
  void setDelayEnabled(bool enabled) { gDelayEnabled = enabled; }

  void forceSystemState(SystemState state) {
    manualOverrideEnabled = true;
    hasOverrideTakenEffect = false;
    systemPrint("[System] Manual override enabled.");
    overrideState = state;

    if (state == IDLE) {
      // Stop peripherals right away and return controllers to true IDLE.
      Speaker::resetState();
      Light::resetState();
    }
  }

  void releaseOverride() {
    manualOverrideEnabled = false;
    hasOverrideTakenEffect = false;
    systemPrint("[System] Manual override released.");
  }

  void begin() {
    Light::init();
    Speaker::init(Serial1);
  }

  void noteProgress() {
    lastProgressMs = millis();
  }

  void updateSystemState() {
    // Always update low-level FSMs
    Speaker::updateSpeakerState();
    Light::updateLightState();

    static bool syncInitialized = false;

    if (manualOverrideEnabled) {
      if (!hasOverrideTakenEffect && overrideState != currentState) {
        systemPrint("Current State: ");
        systemPrintln(stateToString(currentState));

        systemPrint("Override State: ");
        systemPrintln(stateToString(overrideState));

        systemPrint("Forcing override state.");
        enterState(currentState, prevState, overrideState);
        hasOverrideTakenEffect = true;
        return;
        /*
          State Machine Rule:
            If you’re transitioning between states, 
            you usually do not continue running the rest of the current state’s logic in the same cycle.
        */
      }
    } else {
      hasOverrideTakenEffect = false; // Reset flag when override is no longer active
    }

    // Reset SYNC entry guard when not in SYNC
    if (currentState != SYNC) { syncInitialized = false; }

    switch (currentState) {

      case IDLE: {
        Speaker::resetState();
        Light::resetState();
        break;
      }

      case PRESYNC: {
        // Pick random track & light pattern
        nextTrack = getRandom(1, TOTAL_TRACKS, Speaker::currentTrack);
        systemPrint("[Speaker] Selected new track: ");
        systemPrintln(nextTrack);

        const LightPattern& pattern = lightPatterns[nextTrack - 1];
        systemPrint("[Light] Selected pattern — step: ");
        systemPrint(pattern.brightnessStepUs);
        systemPrint(" µs, cycles: ");
        systemPrintln(pattern.cyclesPerStep);
        Light::setPattern(pattern.brightnessStepUs, pattern.cyclesPerStep);

        // Production observer: show chosen track/pattern once per cycle (when Serial attached)
        if (Serial && !DEBUG_MODE) {
          Serial.print("[Cycle] Selected: track=");
          Serial.print(nextTrack);
          Serial.print(" pattern=");
          Serial.println(nextTrack);
        }

        enterState(currentState, prevState, SYNC);
        break;
      }

      case SYNC: {
        // Run entry actions exactly once per SYNC state
        if (!syncInitialized) {
          Speaker::startPlaybackWithTrack(nextTrack, 1);
          Light::startFadeIn();
          syncInitialized = true; // guard to avoid re-triggering each loop
        }
        // Progress when speaker finishes
        if (Speaker::updateSpeakerState() == Speaker::IDLE) {
          enterState(currentState, prevState, EXITSYNC);
        }
        break;
      }

      case EXITSYNC: {
        Light::pauseFade();
        if (isDelayEnabled())
          enterState(currentState, prevState, PREDELAY); // System runs the delay
        else
          enterState(currentState, prevState, PRESYNC);  // No delay, return to sync
        break;
      }

      case PREDELAY: {
        currentDelayIdx = getRandom(0, TOTAL_DELAYS - 1);
        currentDelay = DELAYS[currentDelayIdx];
        // Production observer: announce randomized delay choice (when Serial attached)
        if (Serial && !DEBUG_MODE) {
          Serial.print("[Delay] Selected: idx=");
          Serial.print(currentDelayIdx);
          Serial.print(" (");
          Serial.print(currentDelay);
          Serial.println(" ms)");
        }
        systemPrint("[Delay] Waiting ");
        systemPrint(currentDelay);
        systemPrintln(" ms...");
        delayStart = millis();
        enterState(currentState, prevState, DELAY);
        break;
      }

      case DELAY: {
        if (millis() - delayStart > currentDelay) {
          systemPrintln("[Delay] Done.");
          enterState(currentState, prevState, EXITDELAY);
        }
        break;
      }

      case EXITDELAY: {
        enterState(currentState, prevState, PRESYNC);
        break;
      }
    } // end switch (currentState)
  } // end updateSystemState()
} // end namespace SystemManager