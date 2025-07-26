#include <Arduino.h>
#include "RtcScheduler.h"
#include "Config.h"

struct TestCase {
  const char* label;
  DateTime now;
  DateTime expectedStart;
  DateTime expectedEnd;
  bool expectedIsActive;
};

TestCase tests[] = {
  { "#1", DateTime(2025, 6, 24, 18, 0, 0),  DateTime(2025, 6, 24, 19, 30, 0), DateTime(2025, 6, 25, 5, 30, 0), false },
  { "#2", DateTime(2025, 6, 24, 19, 30, 0), DateTime(2025, 6, 24, 19, 30, 0), DateTime(2025, 6, 25, 5, 30, 0), true  },
  { "#3", DateTime(2025, 6, 24, 23, 59, 0), DateTime(2025, 6, 24, 19, 30, 0), DateTime(2025, 6, 25, 5, 30, 0), true  },
  { "#4", DateTime(2025, 6, 25, 2, 0, 0),   DateTime(2025, 6, 24, 19, 30, 0), DateTime(2025, 6, 25, 5, 30, 0), true  },
  { "#5", DateTime(2025, 6, 25, 5, 30, 0),  DateTime(2025, 6, 25, 19, 30, 0), DateTime(2025, 6, 26, 5, 30, 0), false },
  { "#6", DateTime(2025, 6, 25, 6, 0, 0),   DateTime(2025, 6, 25, 19, 30, 0), DateTime(2025, 6, 26, 5, 30, 0), false },
  { "#7", DateTime(2025, 6, 25, 19, 30, 0), DateTime(2025, 6, 25, 19, 30, 0), DateTime(2025, 6, 26, 5, 30, 0), true  },
  { "#8", DateTime(2025, 6, 25, 5, 29, 0),  DateTime(2025, 6, 24, 19, 30, 0), DateTime(2025, 6, 25, 5, 30, 0), true  },
  { "#9", DateTime(2025, 6, 25, 5, 31, 0),  DateTime(2025, 6, 25, 19, 30, 0), DateTime(2025, 6, 26, 5, 30, 0), false },
  { "#10", DateTime(2025, 6, 24, 0, 0, 0),  DateTime(2025, 6, 23, 19, 30, 0), DateTime(2025, 6, 24, 5, 30, 0), true  }
};

void runTest(const TestCase& test) {
  auto window = RtcScheduler::getActiveWindow(test.now);
  bool actualActive = RtcScheduler::isActiveWindow(window, test.now);

  Serial.print(test.label); Serial.print(": ");
  Serial.print(test.now.timestamp()); Serial.print(" | ");

  Serial.print("Start: "); Serial.print(window.start.timestamp()); Serial.print(" | ");
  Serial.print("End: "); Serial.print(window.end.timestamp()); Serial.print(" | ");

  Serial.print("Expected: "); Serial.print(test.expectedIsActive ? "YES" : "NO"); Serial.print(" | ");
  Serial.print("Actual: "); Serial.print(actualActive ? "YES" : "NO"); Serial.print(" | ");

  if (window.start == test.expectedStart && window.end == test.expectedEnd && actualActive == test.expectedIsActive) {
    Serial.println("✅ PASS");
  } else {
    Serial.println("❌ FAIL");
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000);
  Serial.println("=== RTC Scheduler Unit Tests ===");
  RtcScheduler::begin();

  for (const auto& test : tests) {
    runTest(test);
  }
}

void loop() {
  // Nothing
}