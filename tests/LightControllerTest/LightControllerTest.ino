#include <Arduino.h>
#include "LightController.h"

enum class FakeSpeakerState { STOPPED, PLAYING };

FakeSpeakerState fakeSpeaker = FakeSpeakerState::STOPPED;
unsigned long stateChangeTime = 0;
const unsigned long PLAY_DURATION = 20000;   // 20 sec
const unsigned long STOP_DURATION = 10000;   // 10 sec

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);

  Serial.println("===== Simulated System Loop: Light ↔ Speaker Sync (Alternating) =====");

  LightController::begin();
  fakeSpeaker = FakeSpeakerState::PLAYING;
  stateChangeTime = millis();

  Serial.println("[FakeSpeaker] Simulated PLAYING state begins");
}

void loop() {
  // === Speaker-Light Sync ===
  if (fakeSpeaker == FakeSpeakerState::PLAYING) {
    if (!LightController::isRunning()) {
      LightController::start();
    }

    if (millis() - stateChangeTime > PLAY_DURATION) {
      fakeSpeaker = FakeSpeakerState::STOPPED;
      LightController::stop();
      Serial.println("[FakeSpeaker] Simulated STOPPED");
      stateChangeTime = millis();
    }
  } else {
    if (millis() - stateChangeTime > STOP_DURATION) {
      fakeSpeaker = FakeSpeakerState::PLAYING;
      Serial.println("[FakeSpeaker] Simulated PLAYING state resumes");
      stateChangeTime = millis();
    }
  }

  LightController::update();
}