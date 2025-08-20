#include <Wire.h>
#include <RTClib.h>
#include <SPI.h>
#include <SD.h>

RTC_DS3231 rtc;
#define SD_CS_PIN 10
#define LOG_FILENAME "LOG.TXT"

#define TEST_MODE true  // ✅ Set false in field
File logFile;

void log(const String& msg, bool critical = false) {
  if (!TEST_MODE && !critical) {
    Serial.println("[Logger] Non-critical log skipped (not in TEST_MODE)");
    return;
  }

  logFile = SD.open(LOG_FILENAME, FILE_WRITE);
  if (!logFile) {
    Serial.println("[Logger] Failed to open log file.");
    return;
  }

  DateTime now = rtc.now();
  logFile.print(now.timestamp(DateTime::TIMESTAMP_FULL));
  logFile.print(" - ");
  logFile.println(msg);
  logFile.close();
  Serial.print("[Logger] Logged: ");
  Serial.println(msg);
}

void dumpLogs() {
  logFile = SD.open(LOG_FILENAME, FILE_READ);
  if (!logFile) {
    Serial.println("[Logger] Failed to read log file.");
    return;
  }

  Serial.println("=== Dumping LOG.TXT ===");
  while (logFile.available()) {
    Serial.write(logFile.read());
  }
  logFile.close();
}

void clearLog() {
  if (SD.exists(LOG_FILENAME)) {
    SD.remove(LOG_FILENAME);
    Serial.println("[Logger] Log file cleared.");
  } else {
    Serial.println("[Logger] Log file did not exist.");
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial);
  delay(100);  // ✅ Give USB CDC time to catch up

  Wire.begin();

  Serial.println("=== Test 6: Clear Log via Serial ===");

  if (!rtc.begin()) {
    Serial.println("[RTC] Init failed");
    while (true);
  }

  if (!SD.begin(SD_CS_PIN)) {
    Serial.println("[SD] Init failed");
    while (true);
  }
  Serial.println("[SD] Card initialized.");

  // Log on every boot
  log("Test6: System started/rebooted", true);
  dumpLogs();
}

void loop() {
  // Listen for Serial command
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();

    if (cmd.equalsIgnoreCase("CLEAR")) {
      clearLog();
    } else if (cmd.equalsIgnoreCase("DUMP")) {
      dumpLogs();
    } else {
      Serial.println("[Logger] Unknown command. Try CLEAR or DUMP.");
    }
  }

  delay(100);
}