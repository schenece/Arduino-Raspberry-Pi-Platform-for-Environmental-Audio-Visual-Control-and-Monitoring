#define lightPrint(x)   if (DEBUG_MODE && DEBUG_MODE_LIGHT) debugPrint(x)
#define lightPrintln(x) if (DEBUG_MODE && DEBUG_MODE_LIGHT) debugPrintln(x)

#include "common_utils.h"
#include "LightController.h"

// #define SIMULATE_FADE

// === Control Parameters ===
namespace Light {

    constexpr unsigned int delayForBrightestUs = 1400;
    constexpr unsigned int delayForDarkestUs = 7800;

    // Default constants (single source of truth)
    constexpr unsigned int ZC_COOLDOWN_DEFAULT = 2;

// === Internal State ===

    unsigned int brightnessStepUs = 0;
    unsigned int cyclesPerStep = 0;

    static unsigned int cycleCounter = 0;
    unsigned long fakeFadeStart = 0;

    LightState currentState = IDLE;
    LightState prevState = IDLE;

    unsigned int zcCooldownCycles = ZC_COOLDOWN_DEFAULT;
    unsigned int delayTimeUs = delayForDarkestUs;

    int fadeStep = 0;
    unsigned int fadeStart = delayForDarkestUs;
    unsigned int fadeEnd = delayForBrightestUs;

    bool triggerPending = false;

    bool isFadeIn = false;
    bool isFadeOut = false;

    constexpr unsigned int TRIAC_PULSE_WIDTH_US = 50;

    void enterState(LightState& current, LightState& prev, LightState next) {
        if (current != next) {
            prev = current;
            current = next;
            lightPrint("[Light] -> ");
            lightPrintln(lightStateToString(next));
        }
    }

    void setPattern(unsigned int brightnessStep, unsigned int cycles) {
        brightnessStepUs = brightnessStep;
        cyclesPerStep = cycles;
        lightPrint("[Light] Pattern updated: step = ");
        lightPrint(brightnessStepUs);
        lightPrint(" µs, cycles = ");
        lightPrintln(cyclesPerStep);
    }

    void sendTriacTrigger(unsigned int delayUs) {
        delayMicroseconds(delayUs);
        digitalWrite(DIMMER_PSM_PIN, HIGH);
        delayMicroseconds(TRIAC_PULSE_WIDTH_US); 
        digitalWrite(DIMMER_PSM_PIN, LOW);
    }

    void onZeroCross() {
        triggerPending = true;
    }

    void init() {
        pinMode(DIMMER_ZC_PIN, INPUT);
        pinMode(DIMMER_PSM_PIN, OUTPUT);
        digitalWrite(DIMMER_PSM_PIN, LOW);

        attachInterrupt(digitalPinToInterrupt(DIMMER_ZC_PIN), onZeroCross, RISING);
        
        lightPrintln("[Light] Init complete.");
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

    void startFadeIn() {
        configureFade(true);                // sets fadeStep, fadeStart, fadeEnd
        delayTimeUs = fadeStart;            // initial value
        fakeFadeStart = millis();          
        cycleCounter = 0;
        lightPrint("[Light] Applying pattern (FADE_IN): step = ");
        lightPrint(brightnessStepUs);
        lightPrint(" µs, cycles = ");
        lightPrintln(cyclesPerStep);
        enterState(currentState, prevState, FADE_IN);
    }

    void startFadeOut() {
        configureFade(false);
        delayTimeUs = fadeStart;
        fakeFadeStart = millis();          
        cycleCounter = 0;
        lightPrint("[Light] Applying pattern (FADE_OUT): step = ");
        lightPrint(brightnessStepUs);
        lightPrint(" µs, cycles = ");
        lightPrintln(cyclesPerStep);
        enterState(currentState, prevState, FADE_OUT);
    }

    void stepFade() {
        if (!triggerPending) return;  // Wait until a ZC event is detected
        if (!handleZcCooldown()) return;

        sendTriacTrigger(delayTimeUs);
        
        cycleCounter++;                      
        if (cycleCounter >= cyclesPerStep) {
            cycleCounter = 0;
            delayTimeUs += fadeStep;        
        }

        triggerPending = false;
    }

    void pauseFade() {
        if (currentState != PAUSED) {
            prevState = currentState;
            enterState(currentState, prevState, PAUSED);
        }
    }

    void resumeFade() {
        if (currentState == PAUSED) {
            enterState(currentState, prevState, prevState);
        }
    }

    void resetState() {
        // Clear internal counters/flags so we return to a clean baseline
        triggerPending   = false;
        zcCooldownCycles = ZC_COOLDOWN_DEFAULT;
        cycleCounter     = 0;
        delayTimeUs      = delayForDarkestUs;
        fakeFadeStart    = 0;
        isFadeIn         = false;
        isFadeOut        = false;
        // Ensure TRIAC output is low
        digitalWrite(DIMMER_PSM_PIN, LOW);
        // Enter true IDLE
        enterState(currentState, prevState, IDLE);
    }

    LightState updateLightState() {
        
        // if (currentState == prevState) return currentState;
        
        switch (currentState) {
        
            case FADE_IN:
                #ifdef SIMULATE_FADE
                if (millis() - fakeFadeStart > 3000) { // simulate 3s fade-in
                    enterState(currentState, prevState, FADE_OUT);
                }
                #else
                stepFade();
                if (delayTimeUs <= delayForBrightestUs) {
                    delayTimeUs = delayForBrightestUs;
                    configureFade(false);
                    lightPrintln("[Light] Fade-in ended");
                    enterState(currentState, prevState, FADE_OUT);
                }
                #endif 
                break;

            case FADE_OUT:
                #ifdef SIMULATE_FADE
                if (millis() - fakeFadeStart > 4000) { // Simulate 4s fade-out
                    enterState(currentState, prevState, IDLE);
                }
                #else
                stepFade();
                if (delayTimeUs >= delayForDarkestUs) {
                    delayTimeUs = delayForDarkestUs;
                    lightPrintln("[Light] Fade-out ended");
                    enterState(currentState, prevState, IDLE);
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
    void overridePattern(unsigned int brightnessStep, unsigned int cycles) {
        setPattern(brightnessStep, cycles);
        lightPrint("[Light] Pattern overridden — step: ");
        lightPrint(brightnessStep);
        lightPrint(", cycles: ");
        lightPrintln(cycles);
    }
}