#include "SpeakerCLI.h"
#include "SpeakerManager.h"

String inputBuffer = "";

static void parseSerialCommand(const String& inputRaw);

// Called from `loop()` to check for serial input
void handleSerialInput() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      parseSerialCommand(inputBuffer);
      inputBuffer = "";
    } else if (c != '\r') {
      inputBuffer += c;
    }
  }
}

// Command parser and dispatcher
static void parseSerialCommand(const String& inputRaw) {
  String input = inputRaw;
  input.trim();
  input.toLowerCase();
  String response = "";

  if (input == "next") {
    Speaker::completedPlayCount = 0;
    Speaker::selectNextTrack();
    Speaker::startPlayback();
    response = "[Speaker] Playing next track: " + String(Speaker::currentTrack);
  }

  else if (input == "prev") {
    Speaker::completedPlayCount = 0;
    Speaker::selectPrevTrack();
    Speaker::startPlayback();
    response = "[Speaker] Playing previous track: " + String(Speaker::currentTrack);
  }

  else if (input == "pause") {
    Speaker::pauseTrack();
    response = "[Speaker] Playback paused";
  }

  else if (input == "resume") {
    Speaker::resumeTrack();
    response = "[Speaker] Playback resumed";
  }

  else if (input == "state") {
    response = "[Speaker] State: " + String(Speaker::speakerStateToString(Speaker::currentState));
  }

  else if (input.startsWith("t")) {
    int step = input.substring(1).toInt();
    // runSpeakerTestStep(step);
    // response = "[Test] Ran speaker test step " + String(step);
  }

  if (response.length() > 0) {
    Serial.println(response);
  }
}

// // Only essential speaker test steps
// void runSpeakerTestStep(int step) {
//   switch (step) {
//     case 1:
//       Serial.println("[Test 1] Play track 1 three times");
//       Speaker::startPlaybackWithTrack(1, 3);
//       break;

//     case 2:
//       Serial.println("[Test 2] Pause playback");
//       Speaker::pauseTrack();
//       break;

//     case 3:
//       Serial.println("[Test 3] Resume playback");
//       Speaker::resumeTrack();
//       break;

//     case 4:
//       Serial.println("[Test 4] Play next track");
//       Speaker::selectNextTrack();
//       Speaker::startPlayback();
//       break;

//     case 5:
//       Serial.println("[Test 5] Play previous track");
//       Speaker::selectPrevTrack();
//       Speaker::startPlayback();
//       break;

//     case 6:
//       Serial.print("[Test 6] isPlaying() = ");
//       Serial.println(Speaker::isPlaying() ? "Yes" : "No");
//       break;

//     case 7:
//       Serial.println("[Test 7] Set speaker to IDLE state");
//       Speaker::enterState(Speaker::IDLE);
//       break;

//     default:
//       Serial.println("[Test] Unknown test step.");
//       break;
//   }
// }