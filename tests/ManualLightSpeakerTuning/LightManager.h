#pragma once

#include <Arduino.h>

namespace Light {
    enum LightState {
        IDLE,
        FADE_IN,
        FADE_OUT,
        PAUSED
    };

    // === Setup ===
    void init();

    // === State Management ===
    LightState updateLightState();  // Main FSM update
    void startFadeIn();             // Wrapper to enter FADE_IN state
    void startFadeOut();            // Wrapper to enter FADE_OUT state
    void pauseFade();
    void resumeFade();
    
    // === Debugging or External Hooks (optional) ===
    extern LightState currentState;
    extern LightState nextState;

    const char* lightStateToString(LightState state);
    void enterState(LightState newState);
}
