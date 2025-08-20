#include <Wire.h>
#include <RTClib.h>
#include <DFRobotDFPlayerMini.h>

RTC_DS3231 rtc;
DFRobotDFPlayerMini player;

#define DFPLAYER_BUSY_PIN 8
#define MAX_TRACKS 17  // Adjust if you know the exact number of MP3s

const int TRIGGER_HOUR = 11;
const int TRIGGER_MINUTE = 36;
const int END_HOUR = 13;
const int END_MINUTE = 0;

int currentTrack = 1;
bool isPlaying = false;

void setup() {
  Serial.begin(115200);
  while (!Serial);

  Serial1.begin(9600);  // Metro M0: TX=1, RX=0
  delay(500);

  pinMode(DFPLAYER_BUSY_PIN, INPUT);

  if (!player.begin(Serial1)) {
    Serial.println("[DFPlayer] Init failed");
  } else {
    Serial.println("[DFPlayer] Ready");
    player.volume(10);  // Set volume level
  }

  Wire.begin();
  if (!rtc.begin()) {
    Serial.println("[RTC] Initialization failed!");
    while (true);
  }

  Serial.println("=== Step 8: Time Recognition at Boot ===");

  DateTime now = rtc.now();
  Serial.print("Current time: ");
  Serial.println(now.timestamp(DateTime::TIMESTAMP_TIME));

  Serial.print("Trigger time: ");
  Serial.print(TRIGGER_HOUR);
  Serial.print(":");
  Serial.println(TRIGGER_MINUTE);

  bool withinWindow = (
    (now.hour() > TRIGGER_HOUR || (now.hour() == TRIGGER_HOUR && now.minute() >= TRIGGER_MINUTE)) &&
    (now.hour() < END_HOUR || (now.hour() == END_HOUR && now.minute() < END_MINUTE))
  );

  if (withinWindow) {
    Serial.println("🎵 Booted within ACTIVE window — starting playback.");
    player.play(currentTrack);
    isPlaying = true;
  } else {
    Serial.println("🛑 Booted outside active window — staying silent.");
  }
}

void loop() {
  DateTime now = rtc.now();
  Serial.print("Time: ");
  Serial.println(now.timestamp(DateTime::TIMESTAMP_TIME));

  bool withinWindow = (
    (now.hour() > TRIGGER_HOUR || (now.hour() == TRIGGER_HOUR && now.minute() >= TRIGGER_MINUTE)) &&
    (now.hour() < END_HOUR || (now.hour() == END_HOUR && now.minute() < END_MINUTE))
  );

  if (withinWindow && !isPlaying) {
    Serial.println("🎵 Starting playback — inside time window.");
    currentTrack = 1;
    player.play(currentTrack);
    isPlaying = true;
  }

  if (!withinWindow && isPlaying) {
    Serial.println("⏹ Stopping playback — outside time window.");
    player.stop();
    isPlaying = false;
  }

  if (isPlaying && digitalRead(DFPLAYER_BUSY_PIN) == HIGH) {
    Serial.println("⏭ Track ended. Playing next...");
    delay(300);  // debounce
    currentTrack++;
    if (currentTrack > MAX_TRACKS) currentTrack = 1;
    player.play(currentTrack);
    Serial.print("🎵 Playing track ");
    Serial.println(currentTrack);
  }

  delay(10000);  // Check every 10 seconds
}