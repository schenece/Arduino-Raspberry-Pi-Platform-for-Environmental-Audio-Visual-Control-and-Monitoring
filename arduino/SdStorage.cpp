#include "SdStorage.h"
#include "common_utils.h"
#include <SPI.h>
#include <SD.h>
#include "RtcScheduler.h"
#include "SpeakerController.h"

#define LOG_FILENAME "LOG.TXT"

using namespace RtcScheduler;

namespace SdStorage {

  static File logFile;

  bool begin() {
    if (!SD.begin(SD_CS_PIN)) {
      Serial.println("[Logger] SD init failed!");
      return false;
    }

    Serial.println("[Logger] SD card initialized.");

    return true;
  }

  void log(const String& message, bool critical) {
    if (!isTestMode() && !critical) return;

    // debugPrintln("[Logger] Opening log file...");

    logFile = SD.open(LOG_FILENAME, FILE_WRITE);
    if (!logFile) {
      debugPrintln("[Logger] Failed to open log file for writing.");
      return;
    }

    // debugPrintln("[Logger] Log file opened successfully.");
    // debugPrintln("[Logger] Querying RTC...");

    DateTime now = RtcScheduler::rtc.now();  // Use RTC timestamp
    if (!now.isValid()) {
      logFile.print("INVALID TIME");  // Fallback label
    } else {
      logFile.print(now.timestamp(DateTime::TIMESTAMP_FULL));  // e.g., 2025-05-30T22:13:45
    }
    logFile.print(" - ");
    logFile.println(message);
    logFile.close();

    debugPrintln("[Logger] Log written: " + message);
  }

  void dumpLogs() {
    logFile = SD.open(LOG_FILENAME, FILE_READ);
    if (!logFile) {
      debugPrintln("[Logger] Filed to open log file for reading.");
      return;
    }

    debugPrintln("[Logger] Contents of log file:");
    while (logFile.available()) {
      Serial.write(logFile.read());
    }
    logFile.close();
  }

  void dumpConfig() {
    File f = SD.open("config.txt", FILE_READ);
    if (!f) {
      debugPrintln("[SD] No config.txt found.");
      return;
    }
    int last = -1;
    while (f.available()) {
      last = f.read();
      Serial.write((uint8_t)last);
    }
    // If file didn't end with newline, add a single newline for a clean prompt
    if (last != '\n' && last != '\r') {
      Serial.println();
    }
    f.close();
  }

  void clearConfig() {
    if (SD.exists("config.txt")) {
      SD.remove("config.txt");
      debugPrintln("[SD] config.txt removed");
    } else {
      debugPrintln("[SD] config.txt not found (nothing to clear)");
    }
  }

  void clear() {
    SD.remove(LOG_FILENAME);
    debugPrintln("[Logger] Log file cleared.");
  }

  void saveConfigToSD() {
    // Portable overwrite for Arduino SD: remove old file, then write a fresh one.
    SD.remove("config.txt");
    File cfg = SD.open("config.txt", FILE_WRITE);
    if (!cfg) {
      debugPrintln("[SD] Failed to open config.txt for writing");
      return;
    }

    cfg.println(String("start_hour=")      + RtcScheduler::getStartHour());
    cfg.println(String("start_minute=")    + RtcScheduler::getStartMinute());
    cfg.println(String("duration_hour=")   + RtcScheduler::getDurationHour());
    cfg.println(String("duration_minute=") + RtcScheduler::getDurationMinute());
    cfg.println(String("volume=")          + Speaker::getVolume());

    cfg.flush();
    cfg.close();

    debugPrintln("[SD] config.txt saved");
  }

  void loadConfigFromSD() {
    File configFile = SD.open("config.txt", FILE_READ);
    if (!configFile) {
      debugPrintln("[SD] No config.txt found — using defaults.");
      return;
    }

    // Parse into temporaries first; apply once at the end
    int start_h = RtcScheduler::getStartHour();
    int start_m = RtcScheduler::getStartMinute();
    int dur_h   = RtcScheduler::getDurationHour();
    int dur_m   = RtcScheduler::getDurationMinute();
    int volume  = Speaker::getVolume();

    while (configFile.available()) {
      String line = configFile.readStringUntil('\n');
      line.trim();
      int sepIndex = line.indexOf('=');
      if (sepIndex == -1) continue;

      String key = line.substring(0, sepIndex);
      String value = line.substring(sepIndex + 1);
      value.trim();

      if (key == "start_hour") start_h = value.toInt();
      else if (key == "start_minute") start_m = value.toInt();
      else if (key == "duration_hour") dur_h = value.toInt();
      else if (key == "duration_minute") dur_m = value.toInt();
      else if (key == "volume") volume = value.toInt();
    }

    configFile.close();

    // Apply once
    RtcScheduler::setSchedule(start_h, start_m, dur_h, dur_m);
    Speaker::setVolume(volume);

    debugPrintln("[SD] config.txt loaded");
  }

} // namespace SdStorage