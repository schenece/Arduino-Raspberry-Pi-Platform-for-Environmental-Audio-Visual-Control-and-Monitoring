#include <SPI.h>
#include <SD.h>
#include "SdFaultLogger.h"
#include "RtcScheduler.h"

void setup() {
  Serial.begin(115200);
  while (!Serial);  // Wait for serial monitor (on boards like Metro M0)

  Serial.println("===== SdFaultLogger Test =====");

  RtcScheduler::begin();  // ✅ RTC init

  // === First Init ===
  Serial.println("Calling SdFaultLogger::begin() the FIRST time...");
  bool firstInit = SdFaultLogger::begin();
  Serial.println(firstInit ? "First init: SUCCESS" : "First init: FAIL");

  // === Second Init ===
  Serial.println("Calling SdFaultLogger::begin() the SECOND time...");
  bool secondInit = SdFaultLogger::begin();
  Serial.println(secondInit ? "Second init: SUCCESS" : "Second init: FAIL");

  if (!firstInit || !secondInit) {
    Serial.println("❌ One or both initializations failed. Stopping.");
    return;
  }

  // === Log Test Entries ===
  SdFaultLogger::log("Test log entry after reinit", true);
  SdFaultLogger::log("Non-critical test (should be skipped if TEST_MODE is false)", false);

  // Check if SD card is present and initialize
  if (!SdFaultLogger::begin()) {
    Serial.println("Logger failed to initialize.");
    return;
  }

  // Check if log file already exists BEFORE logging
  if (!SD.exists("LOG.TXT")) {
    Serial.println("File does NOT exist yet.");
  } else {
    Serial.println("File already exists.");
  }

  // // Attempt to log entries
  // SdFaultLogger::log("Test log entry A", true);   // ✅ critical (should log)
  // SdFaultLogger::log("Test log entry B", false);  // 🚫 non-critical (skipped if TEST_MODE is false)

  // Check if log file got created or updated AFTER logging
  if (SD.exists("LOG.TXT")) {
    Serial.println("Log file created or updated!");
  } else {
    Serial.println("Log file creation failed!");
  }

  // // Dump contents to Serial
  // Serial.println("Dumping log contents...");
  // SdFaultLogger::dumpLogs();
}

void loop() {
  // Nothing to do in loop
}
