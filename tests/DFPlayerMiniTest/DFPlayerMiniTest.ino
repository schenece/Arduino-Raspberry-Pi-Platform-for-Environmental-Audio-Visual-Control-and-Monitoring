#include <DFRobotDFPlayerMini.h>

// === Pin Definitions ===
const int DFPLAYER_RX_PIN = 0;        // Arduino RX <- DFPlayer TX
const int DFPLAYER_TX_PIN = 1;        // Arduino TX -> DFPlayer RX
const int DFPLAYER_BUSY_PIN = 8;      // DFPlayer BUSY pin (LOW = playing)

DFRobotDFPlayerMini player;
HardwareSerial& mp3Serial = Serial1;

int currentTrack = 1;
const int maxTracks = 20;             // Adjust to the number of tracks on your SD card

bool isPlaying = false;

void setup() {
  pinMode(DFPLAYER_BUSY_PIN, INPUT);

  Serial.begin(115200);
  while (!Serial);

  Serial.println("=== DFPlayer Autoplay Test ===");

  mp3Serial.begin(9600);
  delay(500);

  if (!player.begin(mp3Serial, true, false)) {
    Serial.println("[❌ ERROR] DFPlayer init failed.");
    Serial.print("Error type: "); Serial.println(player.readType());
    while (1);
  }

  Serial.println("[✅ OK] DFPlayer initialized.");
  player.volume(16);
  delay(300);

  if (player.readFileCounts() == -1) {
      Serial.println("[⚠️] DFPlayer init OK but SD card not detected or unreadable.");
  } else {
      Serial.println("[✅] DFPlayer init OK and SD card detected.");
  }

  // Serial.println("Playing Track 1.");
  // player.play(1);
  
  // Serial.println("Playing Track 2.");
  // player.play(2);

  // Serial.println("Playing Track 3.");
  // player.play(3);

  // Serial.println("Playing Track 4.");
  // player.play(4);

  // Serial.println("Playing Track 5.");
  // player.play(5);

  playCurrentTrack();
}

void loop() {
  static unsigned long lastCheck = 0;
  unsigned long now = millis();

  // Check BUSY pin every 500ms
  if (now - lastCheck > 500) {
    lastCheck = now;
    bool busy = digitalRead(DFPLAYER_BUSY_PIN) == LOW;

    if (busy && !isPlaying) {
      isPlaying = true;
      Serial.print("[🎵] Track "); Serial.print(currentTrack); Serial.println(" started.");
    }

    if (!busy && isPlaying) {
      Serial.print("[✔️] Track "); Serial.print(currentTrack); Serial.println(" finished.");

      isPlaying = false;
      currentTrack = 11;
      if (currentTrack > maxTracks) currentTrack = 1;  // loop back to first track

      delay(500); // let the player settle before next track
      playCurrentTrack();
    }
  }
}

void playCurrentTrack() {
  Serial.print("[ACTION] Playing track "); Serial.println(currentTrack);
  player.play(currentTrack);
}