////////////////////////////////////////////////////////////////////////////
//                          Speaker Manual Test
////////////////////////////////////////////////////////////////////////////

#include <Arduino.h>
#include "SpeakerManager.h"
#include "SpeakerCLI.h"  // <--- Serial command interface

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);  // Wait for Serial Monitor (optional)

  randomSeed(analogRead(A0));          // Good practice for randomized delay selection
  Serial1.begin(DFPLAYER_SERIAL_BAUD); // DFPlayer serial link

  Serial.println("[System] Initializing speaker...");
  if (!Speaker::init(Serial1)) {
    Serial.println("[Error] Speaker init failed!");
    while (true);
  }

  Speaker::setDelayEnabled(false);     // Disable random delays for focused testing

  Serial.println("[System] Setup complete. Playing track 1 once.");
  Speaker::setTrack(3);
  Speaker::setTargetPlayCount(3);
  Speaker::startPlayback();
}

void loop() {
  Speaker::updateSpeakerState();
  handleSerialInput();  // <-- Check for and run manual commands like next, prev
}