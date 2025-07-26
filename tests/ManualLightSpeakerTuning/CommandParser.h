#pragma once

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>
#include "SpeakerManager.h"

// === External State Variables (declare as `extern` if needed from other files) ===
// extern unsigned int brightnessStepUs;
// extern unsigned int cyclesPerStep;
// extern const unsigned int delayForBrightestUs;
// extern const unsigned int delayForDarkestUs;
// extern bool fadingActive;
// extern bool lightEnabled;

extern DFRobotDFPlayerMini player;

void runSpeakerTestStep(int step);

// === Command Handlers ===

// String adjustBrightnessStep(const String& input) {
//   int val = input.substring(1).toInt();
//   if (val >= 1 && val <= (delayForDarkestUs - delayForBrightestUs)) {
//     brightnessStepUs = val;
//     return "[Set] brightnessStepUs = " + String(brightnessStepUs);
//   } else {
//     return "[Error] brightnessStepUs must be 1–" + String(delayForDarkestUs - delayForBrightestUs);
//   }
// }

// String adjustCyclesPerStep(const String& input) {
//   int val = input.substring(1).toInt();
//   if (val >= 1) {
//     cyclesPerStep = val;
//     return "[Set] cyclesPerStep = " + String(cyclesPerStep);
//   } else {
//     return "[Error] cyclesPerStep must be ≥ 1";
//   }
// }

// String stopFading() {
//   fadingActive = false;
//   lightEnabled = false;
//   return "[Fade] Stopped.";
// }

// === Command Router ===

void parseSerialCommand(const String& inputRaw) {
  String input = inputRaw;
  input.trim();
  String response = "";

  // if (input.startsWith("b")) {
  //   response = adjustBrightnessStep(input);
  // }

  // if (input.startsWith("c")) {
  //   response = adjustCyclesPerStep(input);
  // }

  // if (input.equalsIgnoreCase("x")) {
  //   response = stopFading();
  // }

  if (input.equalsIgnoreCase("next")) {
    nextTrack();
    response = "[Speaker] Next track: " + String(currentTrack);
  }

  if (input.equalsIgnoreCase("prev")) {
    prevTrack();
    response = "[Speaker] Previous track: " + String(currentTrack);
  }

  if (input.equalsIgnoreCase("pause")) {
    pauseTrack();
    response = "[Speaker] Playback paused (track " + String(currentTrack) + ")";
  }

  if (input.equalsIgnoreCase("resume")) {
    resumeTrack();
    response = "[Speaker] Playback resumed (track " + String(currentTrack) + ")";
  }

  if (input.startsWith("t")) {
    int step = input.substring(1).toInt();
    runSpeakerTestStep(step);
    response = "[Test] Ran speaker test step " + String(step);
  }

  if (response.length() > 0) {
    Serial.println(response);
  }
}

void runSpeakerTestStep(int step) {
  switch (step) {
    case 1:
      Serial.println("[Test 1] Playing track 1 three times");
      setPlaybackRepeatCount(3);
      playTrack(1);
      currentSpeakerState = PLAYING;
      break;

    case 2:
      Serial.println("[Test 2] Pausing playback");
      pauseTrack();
      currentSpeakerState = PAUSED;
      break;

    case 3:
      Serial.println("[Test 3] Resuming playback");
      resumeTrack();
      currentSpeakerState = PLAYING;
      break;

    case 4:
      Serial.println("[Test 4] Playing next track");
      nextTrack();
      break;

    case 5:
      Serial.println("[Test 5] Playing previous track");
      prevTrack();
      break;

    case 6:
      Serial.print("[Test 6] isPlaying() = ");
      Serial.println(isPlaying() ? "Yes" : "No");
      break;

    case 7:
      Serial.println("[Test 7] Forcing state to IDLE");
      currentSpeakerState = IDLE;
      break;

    default:
      Serial.println("[Test] Unknown test step.");
      break;
  }
}