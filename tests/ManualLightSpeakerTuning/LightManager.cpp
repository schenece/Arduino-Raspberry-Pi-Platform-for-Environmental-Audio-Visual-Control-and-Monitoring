#include "LightManager.h"

// #define SIMULATE_FADE

// === Hardware Pins ===
constexpr uint8_t ZC_PIN = 2;
constexpr uint8_t PSM_PIN = 3;

// === Control Parameters ===
unsigned int brightnessStepUs = 50;
unsigned int cyclesPerStep = 2;
unsigned int delayForBrightestUs = 1400;
unsigned int delayForDarkestUs = 7800;

// === Internal State ===
namespace Light {

    static unsigned long fakeFadeStart = millis();

    LightState currentState = IDLE;
    LightState prevState = IDLE;

    unsigned int zcCooldownCycles = 2;
    unsigned int delayTimeUs = delayForDarkestUs;

    int fadeStep = 0;
    unsigned int fadeStart = delayForDarkestUs;
    unsigned int fadeEnd = delayForBrightestUs;

    bool triggerPending = false;
    unsigned long lastZC = 0;

    bool isFadeIn = false;
    bool isFadeOut = false;

    constexpr unsigned int TRIAC_PULSE_WIDTH_US = 50;

    void sendTriacTrigger(unsigned int delayUs) {
        delayMicroseconds(delayUs);
        digitalWrite(PSM_PIN, HIGH);
        delayMicroseconds(TRIAC_PULSE_WIDTH_US); 
        digitalWrite(PSM_PIN, LOW);
    }

    void onZeroCross() {
        triggerPending = true;
        lastZC = micros();
    }

    void init() {
        pinMode(ZC_PIN, INPUT);
        pinMode(PSM_PIN, OUTPUT);
        digitalWrite(PSM_PIN, LOW);

        attachInterrupt(digitalPinToInterrupt(ZC_PIN), onZeroCross, RISING);
        
        Serial.println("[Light] Init complete.");
    }

    const char* lightStateToString(LightState state) {
        switch (state) {
            case IDLE: return "IDLE";
            case FADE_IN: return "FADE_IN";
            case FADE_OUT: return "FADE_OUT";
            case PAUSED: return "PAUSED";
            default: return "UNKNOWN";
        }
    }

    bool handleZcCooldown() {
        if (zcCooldownCycles > 0) {
            zcCooldownCycles--;
            return false;  // Not ready
        }
        return true;  // Cooldown done, ready to fire
    }

    void configureFade(bool fadeIn) {
        fadeStep  = fadeIn ? -brightnessStepUs : +brightnessStepUs;
        fadeStart = fadeIn ? delayForDarkestUs : delayForBrightestUs;
        fadeEnd   = fadeIn ? delayForBrightestUs : delayForDarkestUs;
    }

    void enterState(LightState newState) {
        if (currentState != newState) {
            prevState = currentState;
            currentState = newState;

            Serial.print("[Light] Entering state: ");
            Serial.println(lightStateToString(newState));
        }
    }

    void startFadeIn() {
        configureFade(true);                 // sets fadeStep, fadeStart, fadeEnd
        delayTimeUs = fadeStart;            // initial value
        fakeFadeStart = millis();  // ← Set here, only once per fade-in
        enterState(FADE_IN);
    }

    void startFadeOut() {
        configureFade(false);
        delayTimeUs = fadeStart;
        enterState(FADE_OUT);
    }

    void stepFade() {
        if (!triggerPending) return;  // Wait until a ZC event is detected
        if (!handleZcCooldown()) return;

        sendTriacTrigger(delayTimeUs);
        delayTimeUs += fadeStep;

        triggerPending = false;
    }

    void pauseFade() {
        if (currentState != PAUSED) {
            prevState = currentState;
            enterState(PAUSED);
        }
    }

    void resumeFade() {
        if (currentState == PAUSED) {
            enterState(prevState);
        }
    }

    LightState updateLightState() {

        switch (currentState) {
            case FADE_IN:
                #ifdef SIMULATE_FADE
                if (millis() - fakeFadeStart > 4500) { // simulate 6s fade
                    enterState(FADE_OUT);
                }
                #else
                stepFade();
                if (delayTimeUs <= delayForBrightestUs) {
                    delayTimeUs = delayForBrightestUs;
                    configureFade(false);
                    Serial.println("[Light] Fade-in ended");
                    enterState(FADE_OUT);
                }
                #endif 
                break;

            case FADE_OUT:
                #ifdef SIMULATE_FADE
                static unsigned long fadeOutStart = millis();
                if (millis() - fadeOutStart > 4500) { // Simulate 6s fade-out
                    enterState(IDLE);
                }
                #else
                stepFade();
                if (delayTimeUs >= delayForDarkestUs) {
                    delayTimeUs = delayForDarkestUs;
                    Serial.println("[Light] Fade-out ended");
                    enterState(IDLE);
                }
                #endif
                break;

            case PAUSED:
                sendTriacTrigger(delayForDarkestUs);
                break;

            case IDLE:
            default:
                break;
        }

        return currentState;
    }
}