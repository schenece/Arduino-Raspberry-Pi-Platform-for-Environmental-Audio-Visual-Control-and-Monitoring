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
  const char* stateToString(SystemState state);
}