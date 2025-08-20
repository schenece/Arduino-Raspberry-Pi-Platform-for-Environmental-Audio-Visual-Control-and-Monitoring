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
    void setPattern(unsigned int brightnessStep, unsigned int cycles);
    void overridePattern(unsigned int brightnessStep, unsigned int cycles);
    void startFadeIn();             // Wrapper to enter FADE_IN state
    void startFadeOut();            // Wrapper to enter FADE_OUT state
    void pauseFade();
    void resumeFade();
    void resetState();            // Hard reset to true IDLE (clears counters/flags)
    
    extern unsigned int brightnessStepUs;
    extern unsigned int cyclesPerStep;
    
    // === Debugging or External Hooks (optional) ===
    extern LightState currentState;
    extern LightState prevState;

    const char* lightStateToString(LightState state);
}
