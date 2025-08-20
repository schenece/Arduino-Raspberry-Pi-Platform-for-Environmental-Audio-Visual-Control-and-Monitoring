#include "TestUI.h"
#include "SpeakerManager.h"
#include "LightManager.h"

namespace TestUI {

    UIState prevState = WAITING_FOR_READY;
    UIState currentState = WAITING_FOR_READY;

    int trackNumber = 0;
    int brightnessStepUs = 0;
    int cyclesPerStep = 0;

    void init() {
        prevState = WAITING_FOR_READY;
        currentState = WAITING_FOR_READY;
    }

    String prompt(const String& message) {
        Serial.println(message);
        String input = "";

        while (input.length() == 0) {
            if (Serial.available()) {
                input = Serial.readStringUntil('\n');
                input.trim();
                input.toLowerCase();
            }
        }
        return input;
    }

    void enterState(UIState newState) {
        prevState = currentState;
        currentState = newState;
    }

    UIState updateUIState() {

        switch (currentState) {
            case WAITING_FOR_READY: {
                String input = prompt("Ready to start testing? (y/n/p)");
                if (input == "y") {
                    enterState(TRACK_SELECTION);
                } else if (input == "n") {
                    Serial.println("Okay, waiting. Press 'y' when ready.");
                    // remain in current state
                } else if (input == "p") {
                    enterState(SESSION_PAUSED);
                }
                break;
            }

            case TRACK_SELECTION: {
                String input = prompt("Which track would you like to test? (1–25 or 'p')");
                if (input == "p") {
                    enterState(SESSION_PAUSED);
                } else {
                    int num = input.toInt();
                    if (num >= 1 && num <= TOTAL_TRACKS) {
                        trackNumber = num;
                        Serial.print("[UI] Selected track ");
                        Serial.println(trackNumber);
                        enterState(FADE_PARAM_CONFIG);
                    } else {
                        Serial.println("[UI] Invalid track number. Please enter 1–25.");
                        // remain in current state
                    }
                }
                break;
            }

            case FADE_PARAM_CONFIG: {
                String bInput = prompt("Enter brightness step (positive number), or 'p' to pause:");
                if (bInput == "p") {
                    enterState(SESSION_PAUSED);
                    break;
                }

                int bVal = bInput.toInt();
                if (bVal <= 0) {
                    Serial.println("[UI] Invalid brightness step. Must be a positive number.");
                    // remain in current state
                    break;
                }
                brightnessStepUs = bVal;

                String cInput = prompt("Enter cycle step (positive number), or 'p' to pause:");
                if (cInput == "p") {
                    enterState(SESSION_PAUSED);
                    break;
                }

                int cVal = cInput.toInt();
                if (cVal <= 0) {
                    Serial.println("[UI] Invalid cycle step. Must be a positive number.");
                    // remain in current state
                    break;
                }
                cyclesPerStep = cVal;

                Serial.print("[UI] Params set: b");
                Serial.print(brightnessStepUs);
                Serial.print(", c");
                Serial.println(cyclesPerStep);

                enterState(SYNC_EXECUTION);
                break;
            }

            case SYNC_EXECUTION: {
                static bool userConfirmed = false;
                static bool syncStarted = false;
                static bool syncCompleted = false;

                if (!userConfirmed) {
                    Serial.print("[UI] Executing sync: Track ");
                    Serial.print(trackNumber);
                    Serial.print(" | b");
                    Serial.print(brightnessStepUs);
                    Serial.print(" | c");
                    Serial.println(cyclesPerStep);
                    
                    String input = prompt("Ready to sync? (y/n/p)");

                    if (input == "p") {
                        enterState(SESSION_PAUSED);
                        break;
                    }

                    if (input == "y") {
                        userConfirmed = true; 
                    } else {
                        Serial.println("Okay, waiting. Press 'y' when ready.");
                    }
                }

                if (userConfirmed && !syncStarted) {
                    Light::startFadeIn();
                    Speaker::startPlaybackWithTrack(trackNumber, 60);
                    syncStarted = true;
                }

                if (syncStarted && !syncCompleted) {
                    Light::updateLightState();
                    Speaker::updateSpeakerState();

                    // Now wait until both return to IDLE — meaning playback + fade are done
                    if (Light::currentState == Light::IDLE && Speaker::currentState == Speaker::IDLE) {
                        syncCompleted = true;
                    }
                }

                if (syncCompleted) {
                    userConfirmed = false;
                    syncStarted = false;
                    syncCompleted = false;
                    enterState(SYNC_COMPLETE);
                }

                break;
            }

            case SYNC_COMPLETE: {
                static bool prompted = false;

                if (!prompted) {
                    Serial.println("[UI] Sync complete.");
                    String input = prompt("Are you happy with the effect? (y/n/p)");
                    prompted = true;

                    if (input == "y") {
                        prompted = false;
                        enterState(TRACK_SELECTION);
                    } else if (input == "n") {
                        prompted = false;
                        enterState(FADE_PARAM_CONFIG);
                    } else if (input == "p") {
                        prompted = false;
                        enterState(SESSION_PAUSED);
                    } else {
                        Serial.println("[UI] Invalid input. Please enter y, n, or p.");
                        prompted = false;
                    }
                }
                break; 
            }

            case SESSION_PAUSED: {
                static bool prompted = false;
                static String input = "";

                if (!prompted) {
                    Serial.println("[UI] Session paused. Type 'y' to resume.");
                    input = prompt("Resume? (y)");
                    prompted = true;
                }

                if (input == "y") {
                    prompted = false;
                    enterState(prevState);  // resume from where we paused
                } else {
                    Serial.println("[UI] Still paused. Type 'y' to continue.");
                    prompted = false;  // allow re-prompt
                }
                break;
            }

            default:
                break;
        }

        return currentState;
    }
}