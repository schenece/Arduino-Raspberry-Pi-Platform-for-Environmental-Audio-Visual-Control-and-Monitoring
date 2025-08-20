#include "MockConfig.h"
#include "FadeTable.h"
#include "MockLightController.h"     // Real fade logic here
#include "SpeakerController.h"

int lastSyncedTrack = -1;
SpeakerState prevState = SpeakerState::STOPPED;

void setup() {
  Serial.begin(115200);
  while (!Serial);

  Serial.println("=== Speaker-Light Hardware Sync Test ===");

  SpeakerController::begin();
  LightController::begin();

  delay(500);
  SpeakerController::start();

  delay(300);
  int firstTrack = SpeakerController::getLastTrack();
  if (firstTrack > 0) {
    int fadeDurationMs = trackDurationsMs[firstTrack - 1] / 2;
    LightController::start(firstTrack, fadeDurationMs);
    lastSyncedTrack = firstTrack;
  }

  prevState = SpeakerController::getState();  // Ensure prevState is synced
}

void loop() {
  SpeakerController::loop();     // Handles auto-next when track ends
  LightController::update();     // Run fade state machine

  // === Sync light to track playback ===
  int currentTrack = SpeakerController::getLastTrack();

  if (currentTrack != lastSyncedTrack && currentTrack > 0) {
    lastSyncedTrack = currentTrack;

    // Lookup duration from FadeTable (in milliseconds)
    int trackDurationMs = trackDurationsMs[currentTrack - 1];

    // Add generous buffer — 50% longer than estimated
    int fadeDurationMs = trackDurationMs / 2;

    LightController::start(currentTrack, fadeDurationMs);
  }

  // === Stop light if track ends ===
  SpeakerState currentState = SpeakerController::getState();
  if (prevState == SpeakerState::PLAYING && currentState != SpeakerState::PLAYING) {
    LightController::stop();
    Serial.println("[Light] Automatically stopped after track ended.");
  }
  prevState = currentState;
}