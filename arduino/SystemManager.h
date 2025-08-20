#pragma once
#include "RtcScheduler.h"
#include "LightController.h"      
#include "SpeakerController.h"

namespace SystemManager {
  enum SystemState {
    IDLE,
    PRESYNC,
    SYNC,
    EXITSYNC,
    PREDELAY,
    DELAY,
    EXITDELAY
  };

  void begin();
  void updateSystemState();

  bool isDelayEnabled();
  void setDelayEnabled(bool enabled);
  
  void forceSystemState(SystemState state);
  void releaseOverride();

  extern bool manualOverrideEnabled;
  extern SystemState currentState;

  // --- Software watchdog heartbeat ---
  // Updated on every top-level state transition and key controller milestones.
  extern unsigned long lastProgressMs;
  // Controllers can call this to mark forward progress.
  void noteProgress();

  const char* stateToString(SystemState state);
}