#include <DFRobotDFPlayerMini.h>

DFRobotDFPlayerMini player;
HardwareSerial& mp3Serial = Serial1;

void setup() {
  Serial.begin(115200);
  while (!Serial);

  Serial.println("===== DFPlayer Direct Playback Test =====");

  mp3Serial.begin(9600);
  delay(500);

  if (!player.begin(mp3Serial, true, false)) {
    Serial.println("[ERROR] DFPlayer initialization failed.");
    return;
  }

  Serial.println("[OK] DFPlayer initialized.");
  player.volume(20);

  delay(1000);
  Serial.println("[ACTION] Attempting to play track 0001.mp3");
  player.play(1);  // Play root file 0001.mp3

  // Wait a moment, then check if it's playing
  delay(1000);
  if (digitalRead(8) == LOW) {
    Serial.println("[✅] DFPlayer is PLAYING.");
  } else {
    Serial.println("[❌] Playback did NOT start.");
  }
}

void loop() {
  // Nothing here
}