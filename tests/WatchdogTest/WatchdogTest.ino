#include <Wire.h>
#include <RTClib.h>
#include <DFRobotDFPlayerMini.h>
#include <Adafruit_SleepyDog.h>

RTC_DS3231 rtc;
DFRobotDFPlayerMini player;

#define DFPLAYER_BUSY_PIN 8
#define DFPLAYER_VOLUME 10
const int DFPLAYER_RETRY_LIMIT = 5;

const int START_HOUR = 16;
const int START_MINUTE = 0;
const int END_HOUR = 16;
const int END_MINUTE = 20;

int currentTrack = 1;
int totalTracks = 0;
bool isPlaying = false;

void setup() {
  Serial.begin(115200);
  while (!Serial);
  Serial.println("=== Test 4: Full Integration & Recovery ===");

  Wire.begin();
  Serial1.begin(9600);
  delay(500);

  if (!rtc.begin()) {
    Serial.println("[RTC] Init failed!");
    while (true);
  }
  if (rtc.lostPower()) {
    Serial.println("[RTC] Lost power. Setting compile time.");
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  DateTime now = rtc.now();
  Serial.print("[RTC] Time: ");
  Serial.println(now.timestamp(DateTime::TIMESTAMP_FULL));

  pinMode(DFPLAYER_BUSY_PIN, INPUT);

  int timeout = Watchdog.enable(8000);
  Serial.print("[WDT] Watchdog timeout: ");
  Serial.print(timeout);
  Serial.println("ms");

  if (!player.begin(Serial1)) {
    Serial.println("[DFPlayer] Init failed!");
  } else {
    player.volume(DFPLAYER_VOLUME);
    totalTracks = player.readFileCounts();
    Serial.print("[DFPlayer] Total tracks: ");
    Serial.println(totalTracks);
  }

  if (isInActiveWindow(now)) {
    Serial.println("🎵 Booted in ACTIVE window — attempting playback...");
    tryPlayTrackWithRetry();
  } else {
    Serial.println("🛑 Booted outside ACTIVE window — idle.");
  }
}

void loop() {
  DateTime now = rtc.now();
  Serial.print("Time: ");
  Serial.println(now.timestamp(DateTime::TIMESTAMP_TIME));

  bool inWindow = isInActiveWindow(now);

  if (inWindow && !isPlaying) {
    Serial.println("🎵 Entered ACTIVE window — attempting playback.");
    tryPlayTrackWithRetry();
  }

  if (!inWindow && isPlaying) {
    Serial.println("⏹ Exited ACTIVE window — stopping playback.");
    player.stop();
    isPlaying = false;
  }

  if (isPlaying && digitalRead(DFPLAYER_BUSY_PIN) == HIGH) {
    Serial.println("⏭ Track ended. Advancing...");
    delay(300);
    currentTrack++;
    if (currentTrack > totalTracks) currentTrack = 1;
    player.play(currentTrack);
    Serial.print("🎵 Playing track ");
    Serial.println(currentTrack);
  }

  Watchdog.reset();
  Serial.println("✅ Watchdog kicked.");
  delay(10000);
}

void tryPlayTrackWithRetry() {
  int failures = 0;
  for (int i = 0; i < DFPLAYER_RETRY_LIMIT; i++) {
    player.play(currentTrack);
    delay(300);
    if (digitalRead(DFPLAYER_BUSY_PIN) == LOW) {
      Serial.print("✅ Playback successful on attempt ");
      Serial.println(i + 1);
      isPlaying = true;
      return;
    } else {
      Serial.print("❌ Playback failed attempt ");
      Serial.println(i + 1);
      failures++;
    }
  }

  Serial.println("🔥 DFPlayer failed too many times — triggering reset.");
  delay(500);
  NVIC_SystemReset();
}

bool isInActiveWindow(DateTime now) {
  if (START_HOUR < END_HOUR || (START_HOUR == END_HOUR && START_MINUTE < END_MINUTE)) {
    return (
      (now.hour() > START_HOUR || (now.hour() == START_HOUR && now.minute() >= START_MINUTE)) &&
      (now.hour() < END_HOUR || (now.hour() == END_HOUR && now.minute() < END_MINUTE))
    );
  } else {
    return (
      (now.hour() > START_HOUR || (now.hour() == START_HOUR && now.minute() >= START_MINUTE)) ||
      (now.hour() < END_HOUR || (now.hour() == END_HOUR && now.minute() < END_MINUTE))
    );
  }
}