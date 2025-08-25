// ================================================================
//  File: SdStorage.cpp
//  Role: Lightweight SD-card persistence for logs and config.
//
//  Responsibilities
//  ----------------
//  • Initialize SD (SPI) and provide simple logging (`log()`).
//  • Persist/load configuration (schedule + volume) via config.txt.
//  • Offer basic inspection/maintenance helpers (dump/clear).
//
//  Timing & Reliability Notes
//  --------------------------
//  • SD writes can block for tens to >100 ms (FAT ops, sector erase/program).
//  • `log()` also queries the RTC over I²C — another potential stall.
//  • Avoid calling `log()` in hot timing paths (e.g., between ZC and TRIAC fire).
//    Prefer edge-triggered, infrequent events or queue logs for later.
//
//  Editing Guidelines
//  ------------------
//  • Keep APIs allocation-free and short; callers may be in time-sensitive loops.
//  • Do not add Serial prints in hot loops; use `debugPrint*` sparingly.
//  • Preserve the critical flag behavior (only-log-when-critical unless test mode).
// ================================================================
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

  // Initialize SD SPI interface and report status. Keep this short; callers
  // typically invoke once during setup().
  bool begin() {
    if (!SD.begin(SD_CS_PIN)) {
      Serial.println("[Logger] SD init failed!");
      return false;
    }

    Serial.println("[Logger] SD card initialized.");

    return true;
  }

  // Append a single log line with an RTC timestamp.
  // Behavior:
  //  • When !isTestMode() and !critical: no-op to avoid runtime overhead.
  //  • On write: open → timestamp via RTC → message → close (blocking SPI + I²C).
  // Notes:
  //  • Opening/closing per call is simple and robust; batching would reduce stalls,
  //    but increases complexity (consider only if needed).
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

    // RTC timestamp: may block briefly; avoid invoking from hot timing paths.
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

  // Dump the contents of LOG.TXT to Serial for quick inspection.
  // Intended for manual use via the CLI; avoid calling from time-critical code.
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

  // Print config.txt (verbatim) to Serial. Useful for debugging current settings.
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

  // Remove config.txt if present. No-op otherwise.
  void clearConfig() {
    if (SD.exists("config.txt")) {
      SD.remove("config.txt");
      debugPrintln("[SD] config.txt removed");
    } else {
      debugPrintln("[SD] config.txt not found (nothing to clear)");
    }
  }

  // Delete LOG.TXT (fresh log on next write).
  void clear() {
    SD.remove(LOG_FILENAME);
    debugPrintln("[Logger] Log file cleared.");
  }

  // Persist the current in-memory configuration to config.txt.
  // Implementation notes:
  //  • Overwrite strategy: remove then write fresh file (safer on Arduino SD libs).
  //  • Writes are blocking; avoid calling in flicker-sensitive windows.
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

  // Load configuration from config.txt, if present.
  // Parsing strategy:
  //  • Read line-by-line, split on '=', trim, and update local temporaries.
  //  • Apply all settings atomically after parsing (prevents partial updates).
  // Defaults:
  //  • If file is missing, keep compiled/default values and return quietly.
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