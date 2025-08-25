// ================================================================
//  File: LightController.cpp
//  Role: Phase-angle dimming controller (TRIAC) + light fade FSM.
//
//  Responsibilities
//  ----------------
//  • Handle zero-cross (ZC) interrupt and microsecond-accurate gate timing.
//  • Implement FADE_IN / FADE_OUT / PAUSED / IDLE state machine.
//  • Provide pattern controls (brightnessStepUs, cyclesPerStep) and debug prints.
//
//  Timing Notes (critical for anti-flicker)
//  ---------------------------------------
//  • All firing times are measured relative to ZC; avoid blocking work between ZC and gate.
//  • Keep TRIAC_PULSE_WIDTH_US short but reliable for your dimmer module (~50 µs typical).
//  • Don’t log/print in hot paths; Serial/SD may stall and shift phase timing.
//
//  Editing Guidelines
//  ------------------
//  • Do NOT change ISR-shared variables without preserving `volatile` and comments below.
//  • If adding new states, ensure they preserve ZC anchoring and don’t fire while PAUSED.
// ================================================================
#define lightPrint(x)   if (DEBUG_MODE && DEBUG_MODE_LIGHT) debugPrint(x)
#define lightPrintln(x) if (DEBUG_MODE && DEBUG_MODE_LIGHT) debugPrintln(x)

#include "common_utils.h"
#include "LightController.h"

// #define SIMULATE_FADE
// When enabled, replaces real fade timing with timed millis()-based transitions
// for visualization/testing without mains/triac hardware.

// === Control Parameters ===
// delayForBrightestUs / delayForDarkestUs define the phase window (relative to ZC)
// used to achieve brightest and darkest output. Darkest must leave guard time
// before the end of the ~8.33 ms half-cycle to avoid late fires.
namespace Light {

    constexpr unsigned int delayForBrightestUs = 1400;
    constexpr unsigned int delayForDarkestUs = 7800;

    // Default constants (single source of truth)
    constexpr unsigned int ZC_COOLDOWN_DEFAULT = 2;
    // One-time startup guard at fade entry: skip the first few ZC ticks to let
    // hardware/firmware settle. This is NOT a per-half-cycle delay.

// === Internal State ===
// These variables drive the fade patterns and ZC-anchored timing. Variables
// written from the ISR are marked `volatile` to ensure visibility across ISR
// and main loop contexts.

    unsigned int brightnessStepUs = 0; // µs to change delayTimeUs per step (fade granularity)
    unsigned int cyclesPerStep = 0;    // number of half-cycles per step (fade rate)

    static unsigned int cycleCounter = 0;
    unsigned long fakeFadeStart = 0;

    LightState currentState = IDLE;
    LightState prevState = IDLE;

    // Decrements only at fade start; not reset each half-cycle (see handleZcCooldown()).
    unsigned int zcCooldownCycles = ZC_COOLDOWN_DEFAULT;
    unsigned int delayTimeUs = delayForDarkestUs;

    int fadeStep = 0;
    unsigned int fadeStart = delayForDarkestUs;
    unsigned int fadeEnd = delayForBrightestUs;

    // ISR <-> main: set in onZeroCross(), consumed in stepFade(). Must be volatile so
    // the compiler always reloads from memory and sees ISR updates.
    volatile bool triggerPending = false;
    // ZC timestamp written by ISR; anchors phase delay calculations. Must be volatile.
    volatile unsigned long zcMicros = 0;         // timestamp of last zero-cross (ISR)

    bool isFadeIn = false;
    bool isFadeOut = false;

    // Ensure TRIAC gate is low and no pending unsynced triggers remain.
    // Used by PAUSED and resetState() to guarantee electrical "off" without
    // altering higher-level fade counters beyond clearing pending triggers.
    static inline void forceTriacOff() {
        triggerPending = false;        // ignore any pending ZC edge
        digitalWrite(DIMMER_PSM_PIN, LOW);  // ensure gate is low (no conduction)
    }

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

    // Blocking microsecond wait + fixed-width gate pulse. Call only from code that
    // has already computed remaining time relative to ZC (see stepFade()).
    void sendTriacTrigger(unsigned int delayUs) {
        delayMicroseconds(delayUs);
        digitalWrite(DIMMER_PSM_PIN, HIGH);
        delayMicroseconds(TRIAC_PULSE_WIDTH_US); 
        digitalWrite(DIMMER_PSM_PIN, LOW);
    }

    // ISR: capture ZC time and arm one pending fire for this half-cycle.
    void onZeroCross() {
        zcMicros = micros();   // anchor each half-cycle with precise time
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

    // One-shot at fade entry: postpone the first few half-cycles, then allow firing.
    bool handleZcCooldown() {
        if (zcCooldownCycles > 0) {
            zcCooldownCycles--;
            return false;  // Not ready
        }
        return true;  // Cooldown done, ready to fire
    }

    // Compute the direction and bounds of the fade. For FADE_IN, delay decreases
    // toward bright; for FADE_OUT, delay increases toward dark.
    void configureFade(bool fadeIn) {
        fadeStep  = fadeIn ? -brightnessStepUs : +brightnessStepUs;
        fadeStart = fadeIn ? delayForDarkestUs : delayForBrightestUs;
        fadeEnd   = fadeIn ? delayForBrightestUs : delayForDarkestUs;
    }

    void startFadeIn() {
        configureFade(true);                // sets fadeStep, fadeStart, fadeEnd
        delayTimeUs = fadeStart;            // initial value
        fakeFadeStart = millis();          // used only by SIMULATE_FADE (timed demo)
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
        fakeFadeStart = millis();          // used only by SIMULATE_FADE (timed demo)
        cycleCounter = 0;
        lightPrint("[Light] Applying pattern (FADE_OUT): step = ");
        lightPrint(brightnessStepUs);
        lightPrint(" µs, cycles = ");
        lightPrintln(cyclesPerStep);
        enterState(currentState, prevState, FADE_OUT);
    }

    // ZC-anchored fade step:
    // 1) Wait for ISR to set triggerPending on a fresh half-cycle.
    // 2) Honor the one-shot zcCooldown at fade entry.
    // 3) Fire the TRIAC after the requested phase delay (relative to ZC),
    //    then advance the fade every `cyclesPerStep` half-cycles.
    // 4) Clear triggerPending so exactly one fire occurs per half-cycle.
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

    // Enter PAUSED without disturbing higher-level fade parameters; electrical off is
    // enforced in updateLightState() via forceTriacOff().
    void pauseFade() {
        if (currentState != PAUSED) {
            prevState = currentState;
            enterState(currentState, prevState, PAUSED);
        }
    }

    // Resume from PAUSED by returning to the previous state (FADE_IN/FADE_OUT).
    void resumeFade() {
        if (currentState == PAUSED) {
            enterState(currentState, prevState, prevState);
        }
    }

    // Hard reset to a safe baseline: clear pending triggers, counters, and flags,
    // ensure TRIAC is off, and enter IDLE.
    void resetState() {
        // Clear internal counters/flags so we return to a clean baseline
        forceTriacOff();
        zcCooldownCycles = ZC_COOLDOWN_DEFAULT;
        cycleCounter     = 0;
        delayTimeUs      = delayForDarkestUs;
        fakeFadeStart    = 0;
        isFadeIn         = false;
        isFadeOut        = false;
        // TRIAC is guaranteed off by forceTriacOff()
        // Enter true IDLE
        enterState(currentState, prevState, IDLE);
    }

    LightState updateLightState() {
        // Only FADE_IN / FADE_OUT may schedule TRIAC firing via stepFade().
        // PAUSED must keep the TRIAC off (forceTriacOff()).
        // if (currentState == prevState) return currentState;
        
        switch (currentState) {
        
            case FADE_IN:
                #ifdef SIMULATE_FADE
                if (millis() - fakeFadeStart > 3000) { // simulate 3s fade-in
                    enterState(currentState, prevState, FADE_OUT);
                }
                #else
                stepFade();  // schedule at most one fire per half-cycle (ZC-anchored)
                if (delayTimeUs <= delayForBrightestUs) {
                    delayTimeUs = delayForBrightestUs; // clamp at bound before transition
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
                stepFade();  // schedule at most one fire per half-cycle (ZC-anchored)
                if (delayTimeUs >= delayForDarkestUs) {
                    delayTimeUs = delayForDarkestUs; // clamp at bound before transition
                    lightPrintln("[Light] Fade-out ended");
                    enterState(currentState, prevState, IDLE);
                }
                #endif
                break;

            case PAUSED:
                // In PAUSED, hold TRIAC fully off. Do not fire unsynchronized phase triggers.
                // This prevents visible flicker during delays and debug "idle" time.
                // NOTE: We intentionally avoid altering fade counters while paused.
                forceTriacOff(); // keep TRIAC fully off while paused
                break;

            case IDLE:
            default:
                break;
        }

        return currentState;
    }
    // One-off manual override for tuning or debug; updated values apply to the
    // next fade start. Use setPattern() for persistent changes.
    void overridePattern(unsigned int brightnessStep, unsigned int cycles) {
        setPattern(brightnessStep, cycles);
        lightPrint("[Light] Pattern overridden — step: ");
        lightPrint(brightnessStep);
        lightPrint(", cycles: ");
        lightPrintln(cycles);
    }
}