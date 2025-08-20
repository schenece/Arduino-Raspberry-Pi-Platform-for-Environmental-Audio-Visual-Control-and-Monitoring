#pragma once

#include <Arduino.h>

namespace TestUI {

    enum UIState {
        WAITING_FOR_READY,
        TRACK_SELECTION,
        FADE_PARAM_CONFIG,
        SYNC_EXECUTION,
        SYNC_COMPLETE,
        SESSION_PAUSED
    };

    extern UIState prevState;
    extern UIState currentState;

    extern int trackNumber;
    extern int brightnessStepUs;
    extern int cyclesPerStep;

    void init();
    UIState updateUIState();
    String prompt(const String& message);
    void enterState(UIState newState);
}