#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

#define ZC_PIN 2
#define PSM_PIN 3
#define DFPLAYER_RX 0  // Serial1 on Adafruit Metro M0
#define DFPLAYER_TX 1
#define DFPLAYER_BUSY_PIN 8
#define DFPLAYER_SERIAL_BAUD 9600
#define DEFAULT_VOLUME 12

DFRobotDFPlayerMini player;
HardwareSerial& mp3Serial = Serial1;

const int trackToTest = 1;

// === Safe firing delay range (empirically stable) ===
const unsigned int delayForBrightestUs = 1500;
const unsigned int delayForDarkestUs  = 7200;

// === User Adjustable Parameters ===
unsigned int brightnessStepUs = 50;
unsigned int cyclesPerStep    = 1;

// === Runtime State ===
volatile bool triggerPending = false;
volatile unsigned long lastZC = 0;

unsigned int delayTimeUs = delayForDarkestUs;
unsigned int cycleCounter = 0;
int fadeDirection = -1;

bool fadingActive = true;
bool lightEnabled = true;
const int holdCyclesAtEnds = 5;
int holdCounter = 0;

void onZeroCross() {
  triggerPending = true;
  lastZC = micros();
}

void playTestTrack() {
  player.play(trackToTest);
  Serial.print("[Speaker] Playing track ");
  Serial.println(trackToTest);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 5000);

  pinMode(ZC_PIN, INPUT);
  pinMode(PSM_PIN, OUTPUT);
  digitalWrite(PSM_PIN, LOW);
  attachInterrupt(digitalPinToInterrupt(ZC_PIN), onZeroCross, RISING);

  pinMode(DFPLAYER_BUSY_PIN, INPUT);
  mp3Serial.begin(DFPLAYER_SERIAL_BAUD);
  delay(200);

  if (!player.begin(mp3Serial, true, false)) {
    Serial.println("[Speaker] DFPlayer not responding.");
  } else {
    player.volume(DEFAULT_VOLUME);
    Serial.print("[Speaker] DFPlayer initialized. Volume: ");
    Serial.println(DEFAULT_VOLUME);
  }

  Serial.println("[Ping-Pong Fade + Track Loop]");
  Serial.println("  bN → brightnessStepUs");
  Serial.println("  cN → cyclesPerStep");
  Serial.println("  x  → stop");

  playTestTrack();  // Start immediately
}

void loop() {
  // === Trigger dimming
  if (triggerPending) {
    triggerPending = false;

    if (lightEnabled) {
      delayMicroseconds(delayTimeUs);
      digitalWrite(PSM_PIN, HIGH);
      delayMicroseconds(50);
      digitalWrite(PSM_PIN, LOW);
    }

    if (fadingActive) {
      cycleCounter++;
      if (cycleCounter >= cyclesPerStep) {
        cycleCounter = 0;
        delayTimeUs += fadeDirection * brightnessStepUs;

        if (delayTimeUs <= delayForBrightestUs) {
          delayTimeUs = delayForBrightestUs;
          if (holdCounter < holdCyclesAtEnds) {
            holdCounter++;
            Serial.println("⏸ Holding at BRIGHTEST...");
          } else {
            fadeDirection = +1;
            holdCounter = 0;
            Serial.println("↘ Fade OUT started.");
          }
        } else if (delayTimeUs >= delayForDarkestUs) {
          delayTimeUs = delayForDarkestUs;
          if (holdCounter < holdCyclesAtEnds) {
            holdCounter++;
            Serial.println("⏸ Holding at DARKEST...");
          } else {
            fadeDirection = -1;
            holdCounter = 0;
            Serial.println("↗ Fade IN started.");
          }
        }

        Serial.print("→ Step: delayTimeUs = ");
        Serial.println(delayTimeUs);
      }
    }
  }

  // // === Loop track when done
  // static bool wasBusy = true;
  // bool nowBusy = digitalRead(DFPLAYER_BUSY_PIN) == LOW;
  // if (!nowBusy && wasBusy) {
  //   delay(100);  // Debounce
  //   playTestTrack();
  // }
  // wasBusy = nowBusy;

  // === Serial controls
  if (Serial.available()) {
    String input = Serial.readStringUntil('\n');
    input.trim();

    if (input.startsWith("c")) {
      int val = input.substring(1).toInt();
      if (val >= 1) {
        cyclesPerStep = val;
        Serial.print("[Set] cyclesPerStep = ");
        Serial.println(cyclesPerStep);
      } else {
        Serial.println("[Error] Must be ≥ 1");
      }
    } else if (input.startsWith("b")) {
      int val = input.substring(1).toInt();
      if (val >= 1 && val <= (delayForDarkestUs - delayForBrightestUs)) {
        brightnessStepUs = val;
        Serial.print("[Set] brightnessStepUs = ");
        Serial.println(brightnessStepUs);
      } else {
        Serial.print("[Error] brightnessStepUs must be 1–");
        Serial.println(delayForDarkestUs - delayForBrightestUs);
      }
    } else if (input.equalsIgnoreCase("x")) {
      fadingActive = false;
      lightEnabled = false;
      Serial.println("[Fade] Stopped.");
    }
  }
}