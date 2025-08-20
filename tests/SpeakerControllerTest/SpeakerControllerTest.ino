#include <DFRobotDFPlayerMini.h>

DFRobotDFPlayerMini player;
HardwareSerial& mp3Serial = Serial1;

const int DFPLAYER_BUSY_PIN = 8;
const int DEFAULT_VOLUME = 10;

void setup() {
  Serial.begin(115200);
  
  // while (!Serial);
  unsigned long start = millis();
  while (!Serial && millis() - start < 2000);  // wait max 2 sec

  pinMode(DFPLAYER_BUSY_PIN, INPUT);

  Serial.println("=== Noise Test: DFPlayer Mini ===");

  mp3Serial.begin(9600);
  delay(1000);

  bool ready = false;
  for (int attempt = 1; attempt <= 3; ++attempt) {
    if (player.begin(mp3Serial, true, false)) {
      ready = true;
      break;
    }
    Serial.print("[Init] Failed. Attempt ");
    Serial.println(attempt);
    delay(1000);
  }

  if (!ready) {
    Serial.println("❌ DFPlayer initialization failed.");
    return;
  }

  player.volume(DEFAULT_VOLUME);
  Serial.print("✅ DFPlayer ready. Volume: ");
  Serial.println(DEFAULT_VOLUME);

  player.play(1);  // Start with track 1
}

void loop() {
  static bool wasPlaying = true;

  if (digitalRead(DFPLAYER_BUSY_PIN) == HIGH && wasPlaying) {
    Serial.println("⏹ Track finished. Replaying...");

    delay(500);  // debounce
    player.play(1);  // Replay same track for noise observation
    wasPlaying = false;
  }

  if (digitalRead(DFPLAYER_BUSY_PIN) == LOW) {
    wasPlaying = true;
  }
}