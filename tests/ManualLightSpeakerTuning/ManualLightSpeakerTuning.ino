#include <Arduino.h>
#include "SpeakerManager.h"
#include "LightManager.h"
#include "TestUI.h"

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);  // Optional wait for serial monitor

  randomSeed(analogRead(A0));
  Serial1.begin(DFPLAYER_SERIAL_BAUD);
  Speaker::init(Serial1);
  Light::init();
  TestUI::init();

  Serial.println("[System] Setup complete. Entering interactive UI mode.");
}

void loop() {
  Light::updateLightState();
  Speaker::updateSpeakerState();

  TestUI::updateUIState();
}

// #include <Arduino.h>
// #include <DFRobotDFPlayerMini.h>

// DFRobotDFPlayerMini player;
// HardwareSerial& mp3Serial = Serial1;

// ////////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////////
// #define ZC_PIN 2
// #define PSM_PIN 3
// #define DFPLAYER_RX 0  // Serial1 on Adafruit Metro M0
// #define DFPLAYER_TX 1
// #define DFPLAYER_BUSY_PIN 8
// #define DFPLAYER_SERIAL_BAUD 9600
// #define DEFAULT_VOLUME 12

// int trackToTest = 1;

// // === Safe firing delay range (empirically stable) ===
// const unsigned int delayForBrightestUs = 1400;
// const unsigned int delayForDarkestUs  = 7800;

// // === User Adjustable Parameters ===
// unsigned int brightnessStepUs = 56;
// unsigned int cyclesPerStep    = 2;

// ////////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////////

// // === Runtime State ===
// volatile bool triggerPending = false;
// volatile unsigned long lastZC = 0;

// unsigned int delayTimeUs = delayForDarkestUs;
// unsigned int cycleCounter = 0;
// int fadeDirection = -1;

// bool fadingActive = true;
// bool lightEnabled = true;
// const int holdCyclesAtEnds = 5;
// int holdCounter = 0;

// unsigned long lastMonitorTime = 0;
// bool prevBusyState = false;

// bool isPaused = false;

// int zcCooldownCycles = 0;  // Suppress TRIAC for a few zero-crosses

// void printThrottled(const String& message, unsigned long intervalMs) {
//   static unsigned long lastPrintTime = 0;
//   unsigned long now = millis();
//   if (now - lastPrintTime >= intervalMs) {
//     Serial.println(message);
//     lastPrintTime = now;
//   }
// }

// void setup() {
//   Serial.begin(115200);
//   while (!Serial && millis() < 5000);

//   pinMode(ZC_PIN, INPUT);
//   pinMode(PSM_PIN, OUTPUT);
//   digitalWrite(PSM_PIN, LOW);
//   attachInterrupt(digitalPinToInterrupt(ZC_PIN), onZeroCross, RISING);

//   pinMode(DFPLAYER_BUSY_PIN, INPUT);
//   mp3Serial.begin(DFPLAYER_SERIAL_BAUD);
//   delay(200);

//   Serial.println("[Ping-Pong Fade + Track Loop]");
//   Serial.println("  bN → brightnessStepUs");
//   Serial.println("  cN → cyclesPerStep");
//   Serial.println("  x  → stop");

//   if (!player.begin(mp3Serial, true, false)) {
//     Serial.println("[Speaker] DFPlayer not responding.");
//   } else {
//     player.volume(DEFAULT_VOLUME);
//     Serial.print("[Speaker] DFPlayer initialized. Volume: ");
//     Serial.println(DEFAULT_VOLUME);

//     // 🎵 Play track once
//     player.play(trackToTest);
//     Serial.print("[Speaker] Playing track ");
//     Serial.println(trackToTest);
//   }
// }

// void loop() {
//   bool isBusy = digitalRead(DFPLAYER_BUSY_PIN) == LOW;
//   if (isBusy != prevBusyState) {
//     Serial.print("[Status] Track ");
//     Serial.print(trackToTest);
//     Serial.print(" is ");
//     Serial.println(isBusy ? "playing." : "stopped.");
//     prevBusyState = isBusy;
//   }

//   // === Trigger dimming
//   if (triggerPending) {
//     triggerPending = false;

//     if (lightEnabled) {
//       if (zcCooldownCycles > 0) {
//         zcCooldownCycles--;
//         // Serial.println("[Light] Skipping TRIAC due to cooldown.");
//         return;
//       }
//       delayMicroseconds(delayTimeUs);
//       digitalWrite(PSM_PIN, HIGH);
//       delayMicroseconds(50);
//       digitalWrite(PSM_PIN, LOW);
//       // Serial.println("[Light] TRIAC pulse triggered.");
//     }

//     if (fadingActive) {
//       cycleCounter++;
//       if (cycleCounter >= cyclesPerStep) {
//         cycleCounter = 0;
//         delayTimeUs += fadeDirection * brightnessStepUs;

//         if (delayTimeUs <= delayForBrightestUs) {
//           delayTimeUs = delayForBrightestUs;
//           if (holdCounter < holdCyclesAtEnds) {
//             holdCounter++;
//             printThrottled("⏸ Holding at BRIGHTEST...", 2000);
//           } else {
//             fadeDirection = +1;
//             holdCounter = 0;
//             Serial.println("↘ Fade OUT started.");
//           }
//         } else if (delayTimeUs >= delayForDarkestUs) {
//           delayTimeUs = delayForDarkestUs;
//           if (holdCounter < holdCyclesAtEnds) {
//             holdCounter++;
//             printThrottled("⏸ Holding at DARKEST...", 2000);
//           } else {
//             fadeDirection = -1;
//             holdCounter = 0;
//             Serial.println("↗ Fade IN started.");
//           }
//         }

//         printThrottled("→ Step: delayTimeUs = " + String(delayTimeUs), 1500);
//       }
//     }
//   }

//   // === Auto-replay track when done
//   isBusy = digitalRead(DFPLAYER_BUSY_PIN) == LOW;
//   if (!isBusy && prevBusyState) {
//     Serial.println("[Speaker] Track ended.");

//     // 💡 Stop light when track ends
//     fadingActive = false;
//     lightEnabled = false;
//     Serial.println("[Light] Fading disabled.");

//     if (!isPaused) {
//       delay(1500);  // Add delay before re-triggering
//       Serial.println("[Speaker] Replaying...");

//       if (trackToTest == 13) {
//         Serial.println("[Note] Track 13 missing. Skipping to 14.");
//         trackToTest = 14;
//       }
//       player.play(trackToTest);

//       // 💡 Re-enable light when new track starts
//       fadingActive = true;
//       lightEnabled = true;
//       zcCooldownCycles = 2;
//       Serial.println("[Light] Fading re-enabled.");
//     } else {
//       Serial.println("[Pause] Not replaying due to pause.");
//     }
//   }

//   prevBusyState = isBusy;

//   // === Serial controls
//   if (Serial.available()) {
//     String input = Serial.readStringUntil('\n');
//     input.trim();

//     if (input.startsWith("c")) {
//       int val = input.substring(1).toInt();
//       if (val >= 1) {
//         cyclesPerStep = val;
//         Serial.print("[Set] cyclesPerStep = ");
//         Serial.println(cyclesPerStep);
//       } else {
//         Serial.println("[Error] Must be ≥ 1");
//       }
//     } else if (input.startsWith("b")) {
//       int val = input.substring(1).toInt();
//       if (val >= 1 && val <= (delayForDarkestUs - delayForBrightestUs)) {
//         brightnessStepUs = val;
//         Serial.print("[Set] brightnessStepUs = ");
//         Serial.println(brightnessStepUs);
//       } else {
//         Serial.print("[Error] brightnessStepUs must be 1–");
//         Serial.println(delayForDarkestUs - delayForBrightestUs);
//       }
//     } else if (input.equalsIgnoreCase("x")) {
//       fadingActive = false;
//       lightEnabled = false;
//       Serial.println("[Fade] Stopped.");
//     } else if (input.equalsIgnoreCase("prev")) {
//       trackToTest--;
//       if (trackToTest < 1) trackToTest = 24;
//       if (trackToTest == 13) {
//         Serial.println("[Note] Track 13 missing. Skipping to 12.");
//         trackToTest = 12;
//       }

//       isPaused = false;
//       Serial.print("[Speaker] Going back to track ");
//       Serial.println(trackToTest);
//       player.play(trackToTest);
//     } else if (input.equalsIgnoreCase("next")) {
//       trackToTest++;
//       if (trackToTest > 24) trackToTest = 1;
//       if (trackToTest == 13) {
//         Serial.println("[Note] Track 13 missing. Skipping to 14.");
//         trackToTest = 14;
//       }

//       isPaused = false;
//       Serial.print("[Speaker] Advancing to track ");
//       Serial.println(trackToTest);
//       player.play(trackToTest);
//     } else if (input.equalsIgnoreCase("pause")) {
//       player.pause();
//       isPaused = true;
//       fadingActive = false;
//       lightEnabled = false;
//       Serial.println("[Pause] Speaker and light fading paused.");
//     } else if (input.equalsIgnoreCase("resume")) {
//       isPaused = false;
//       if (trackToTest == 13) {
//         Serial.println("[Note] Track 13 missing. Skipping to 14.");
//         trackToTest = 14;
//       }
//       player.play(trackToTest);
//       fadingActive = true;
//       lightEnabled = true;
//       zcCooldownCycles = 2;
//       Serial.print("[Resume] Resuming playback: track ");
//       Serial.println(trackToTest);
//     }
//   }
// }