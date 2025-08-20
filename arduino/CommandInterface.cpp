#include "Config.h"

// Debug mode flag externs
extern bool DEBUG_MODE;
extern bool DEBUG_MODE_LIGHT;
extern bool DEBUG_MODE_SPEAKER;
extern bool DEBUG_MODE_SYSTEM;

#include "SdStorage.h"
#include "CommandInterface.h"
#include "RtcScheduler.h"
#include "SystemManager.h"
#include "SpeakerController.h"
#include "common_utils.h"

bool promptPersistToSD() {
    Serial.print("[Prompt] Save this setting permanently? (y/n): ");
    while (!Serial.available());
    char c = Serial.read();
    Serial.println(c);
    if (c == 'y' || c == 'Y') {
        return true;
    } else {
        Serial.println("[Prompt] Skipped saving.");
        return false;
    }
}

namespace {
  String inputBuffer;

  // Helper: check if a string is a non-empty unsigned integer (all digits)
  bool isUnsignedNumber(const String& s) {
    if (s.length() == 0) return false;
    for (unsigned int i = 0; i < s.length(); ++i) {
      if (!isDigit(s.charAt(i))) return false;
    }
    return true;
  }

  void printHelp() {
    Serial.println(F("=== Available Commands ==="));
    Serial.println(F("force_active         -> Force system ON (debug mode only)"));
    Serial.println(F("force_idle           -> Force system OFF (debug mode only)"));
    Serial.println(F("release_override     -> Return control to RTC schedule"));
    Serial.println(F("set_start HH:MM      -> Set schedule start time"));
    Serial.println(F("set_duration HH:MM   -> Set schedule duration"));
    Serial.println(F("show_schedule        -> Show active schedule + computed window"));
    Serial.println(F("show_config          -> Show raw config.txt values"));
    Serial.println(F("pause / resume       -> Control playback manually"));
    Serial.println(F("next / prev          -> Skip tracks"));
    Serial.println(F("volNN                -> Set volume (e.g. vol20)"));
    Serial.println(F("get_volume           -> Report current volume"));
    Serial.println(F("delay on|off|?       -> Enable/disable/random delay between cycles"));
    Serial.println(F("set_delay 0|1        -> Same as delay on/off"));
    Serial.println(F("tune_track N         -> Loop track N + apply matching light pattern"));
    Serial.println(F("bNNN / cNNN          -> Adjust brightnessStepUs / cyclesPerStep in tune"));
    Serial.println(F("show_log             -> Print recent SD log entries"));
    Serial.println(F("clear_log           -> Clear SD log.txt (one-time cleanup)"));
    Serial.println(F("debug 0|1            -> 0=Production (RTC controlled), 1=Debug (manual)"));
    Serial.println(F("========================="));
  }

  void showSchedule() {
    int sh = RtcScheduler::getStartHour();
    int sm = RtcScheduler::getStartMinute();
    int dh = RtcScheduler::getDurationHour();
    int dm = RtcScheduler::getDurationMinute();

    Serial.print(F("[Schedule] Start time: "));
    if (sh < 10) Serial.print('0');
    Serial.print(sh);
    Serial.print(':');
    if (sm < 10) Serial.print('0');
    Serial.println(sm);

    Serial.print(F("[Schedule] Duration: "));
    Serial.print(dh);
    Serial.print('h');
    Serial.print(' ');
    if (dm < 10) Serial.print('0');
    Serial.print(dm);
    Serial.println('m');

    // Also show the computed active window for current RTC time
    DateTime now = RtcScheduler::rtc.now();
    RtcScheduler::ActiveWindow w = RtcScheduler::getActiveWindow(now);
    Serial.print(F("[Schedule] Active window: "));
    Serial.print(w.start.timestamp());
    Serial.print(F(" → "));
    Serial.println(w.end.timestamp());
  }

  void logStateChange(const String& message) {
    if (isTestMode()) {
      Serial.print("[Log] "); Serial.println(message);
    } else {
      SdStorage::log(message, true);  // Only log critical events
    }
  }
}

void CommandInterface::begin() {
  Serial.println(F("[CommandInterface] Ready. Type 'help'"));
}

void CommandInterface::handleSerial() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      inputBuffer.trim();
      Serial.print(">> [Command Received] "); Serial.println(inputBuffer); 
      
      if (inputBuffer.length() == 0) return;

      // Core command handling

      // NOTE: We intentionally use a single 'else if' chain here because commands are mutually exclusive.
      // Using plain 'if' statements would risk multiple matches for a single input, and costs extra work.
      if (inputBuffer == "help") {
        printHelp();
      }

      // ===== Manual Override (Debug-only) =====
      else if (inputBuffer == "force_active") {
        SystemManager::forceSystemState(SystemManager::PRESYNC);
        logStateChange("Manual override: ACTIVE");
      }
      else if (inputBuffer == "force_idle") {
        SystemManager::forceSystemState(SystemManager::IDLE);
        logStateChange("Manual override: IDLE");
      }
      else if (inputBuffer == "release_override") {
        SystemManager::releaseOverride();
        logStateChange("Manual override released");
      }


      // ===== Schedule =====
      else if (inputBuffer.startsWith("set_start ")) {
        int h, m;
        sscanf(inputBuffer.c_str(), "set_start %d:%d", &h, &m);
        RtcScheduler::setSchedule(h, m, RtcScheduler::getDurationHour(), RtcScheduler::getDurationMinute());
        Serial.print("[Set] Start time updated to ");
        Serial.print(h); Serial.print(":"); Serial.println(m);
        if (promptPersistToSD()) {
          SdStorage::saveConfigToSD();
        }
      }
      else if (inputBuffer.startsWith("set_duration ")) {
        int h, m;
        sscanf(inputBuffer.c_str(), "set_duration %d:%d", &h, &m);
        RtcScheduler::setSchedule(RtcScheduler::getStartHour(), RtcScheduler::getStartMinute(), h, m);
        Serial.print("[Set] Duration updated to ");
        Serial.print(h); Serial.print("h "); Serial.print(m); Serial.println("m");
        if (promptPersistToSD()) {
          SdStorage::saveConfigToSD();
        }
      }


      // ===== Config IO =====
      else if (inputBuffer == "show_schedule") {
        showSchedule();
      }
      else if (inputBuffer == "show_config") {
        SdStorage::dumpConfig();
      }
      else if (inputBuffer == "save_config") {
        SdStorage::saveConfigToSD();
      }
      else if (inputBuffer == "clear_config") {
        SdStorage::clearConfig();
      }


      // ===== Volume =====
      else if (inputBuffer.startsWith("vol")) {
        // Shorthand: volNN where NN is 0-30
        String vs = inputBuffer.substring(3);
        vs.trim();
        if (vs.length() == 0) {
          Serial.println("[Speaker] Usage: volNN (e.g., vol20)");
        } else {
          int v = vs.toInt();
          if (v < 0 || v > 30) {
            Serial.println("[Speaker] Volume must be 0..30.");
          } else {
            Speaker::setVolume(v);
            if (promptPersistToSD()) {
              SdStorage::saveConfigToSD();
            }
          }
        }
      }
      else if (inputBuffer == "get_volume") {
        Serial.print("[Speaker] Current volume: ");
        Serial.println(Speaker::getVolume());
      }


      // ===== Delay Control =====
      else if (inputBuffer == "delay ?") {
        Serial.print("[Delay] Enabled: ");
        Serial.println(SystemManager::isDelayEnabled() ? "YES" : "NO");
      }
      else if (inputBuffer == "delay on") {
        SystemManager::setDelayEnabled(true);
        Serial.println("[Delay] Enabled.");
      }
      else if (inputBuffer == "delay off") {
        SystemManager::setDelayEnabled(false);
        Serial.println("[Delay] Disabled.");
      }


      // ===== Logs =====
      else if (inputBuffer == "show_log") {
        SdStorage::dumpLogs();
      }
      else if (inputBuffer == "clear_log") {
        SdStorage::clear();
        Serial.println("[Log] log.txt cleared.");
      }

      // ===== Tuning (Debug-only) =====
      else if (inputBuffer.startsWith("tune_track ")) {
        if (!DEBUG_MODE) return;
        // Ensure SystemManager isn't enforcing IDLE while tuning (controller-only path)
        SystemManager::releaseOverride();
        int t = inputBuffer.substring(11).toInt();
        if (t >= 1 && t <= TOTAL_TRACKS) {
          Speaker::startPlaybackWithTrack(t, 9999);  // Large count = loop for tuning
          const LightPattern& pattern = lightPatterns[t - 1];
          Light::setPattern(pattern.brightnessStepUs, pattern.cyclesPerStep);
          Light::startFadeIn();
          Serial.print("[Tune] Track "); Serial.print(t); Serial.println(" tuning started.");
          Serial.print("[Tune] Light pattern applied — step: ");
          Serial.print(Light::brightnessStepUs);
          Serial.print(" µs, cycles: ");
          Serial.println(Light::cyclesPerStep);
        } else {
          Serial.println("[Tune] Invalid track number.");
        }
      }
      else if (inputBuffer.startsWith("b")) {
        if (!DEBUG_MODE) return;
        String arg = inputBuffer.substring(1); arg.trim();
        if (!isUnsignedNumber(arg)) {
          Serial.println("[Tune] Usage: bNNN (numeric)");
        } else {
          int val = arg.toInt();
          Light::setPattern(val, Light::cyclesPerStep);
          Serial.print("[Tune] brightnessStepUs set to "); Serial.println(val);
          Serial.println("[Tune] Pattern will be used on next FADE start.");
        }
      }
      else if (inputBuffer.startsWith("c")) {
        if (!DEBUG_MODE) return;
        String arg = inputBuffer.substring(1); arg.trim();
        if (!isUnsignedNumber(arg)) {
          Serial.println("[Tune] Usage: cNNN (numeric)");
        } else {
          int val = arg.toInt();
          Light::setPattern(Light::brightnessStepUs, val);
          Serial.print("[Tune] cyclesPerStep set to "); Serial.println(val);
          Serial.println("[Tune] Pattern will be used on next FADE start.");
        }
      }
      else if (inputBuffer == "tune_stop" || inputBuffer == "stop") {
        if (!DEBUG_MODE) return;
        // Stop audio/light and return to a quiet debug "lobby"
        SystemManager::releaseOverride();  // ensure FSM isn't forcing anything
        Speaker::resetState();
        Light::resetState();
        Serial.println("[Tune] Stopped. Back to DEBUG idle.");
      }


      // ===== Playback Control =====
      else if (inputBuffer == "pause") {
        Serial.println("[CommandInterface] pause command received");
        Speaker::pauseTrack();
      }
      else if (inputBuffer == "resume") {
        Speaker::resumeTrack();
      }
      else if (inputBuffer == "next") {
        SystemManager::releaseOverride();  // controller-only manual action
        Speaker::selectNextTrack();
        Speaker::startPlayback();
      }
      else if (inputBuffer == "prev") {
        Serial.println("[CommandInterface] prev command received");
        SystemManager::releaseOverride();  // controller-only manual action
        Speaker::selectPrevTrack();
        Speaker::startPlayback();
      }

      // ===== Debug Mode & Flags =====
      else if (inputBuffer == "debug off") {
        DEBUG_MODE = false;
        Serial.println("[Debug] DEBUG_MODE = OFF");
        // Back to production: clear manual override so RTC gating resumes.
        SystemManager::releaseOverride();
        Serial.println("[Debug] RTC gating enabled. Manual override released.");
        // Immediately realign to the current RTC window.
        DateTime now = RtcScheduler::rtc.now();
        RtcScheduler::ActiveWindow w = RtcScheduler::getActiveWindow(now);
        if (RtcScheduler::isActiveWindow(w, now)) {
          SystemManager::forceSystemState(SystemManager::PRESYNC);
          SdStorage::log("System -> ACTIVE (debug off)", true);
          Serial.println("[Debug] realign: inside window -> ACTIVE (debug off)");
        } else {
          SystemManager::forceSystemState(SystemManager::IDLE);
          SdStorage::log("System -> IDLE (debug off)", true);
          Serial.println("[Debug] realign: outside window -> IDLE (debug off)");
        }
      }
      else if (inputBuffer == "debug on") {
        DEBUG_MODE = true;
        Serial.println("[Debug] DEBUG_MODE = ON");
        Serial.println("[Debug] RTC gating disabled. Use force_active / force_idle to drive the system.");
        // Safety: silence outputs immediately when entering debug
        SystemManager::forceSystemState(SystemManager::IDLE);
        SystemManager::releaseOverride();  // don't keep a latch that would pause controller-only playback
      }
      else if (inputBuffer.startsWith("debug ")) {
        int val = inputBuffer.substring(6).toInt();
        DEBUG_MODE = (val != 0);
        Serial.print("[Debug] DEBUG_MODE = "); Serial.println(DEBUG_MODE);
        if (DEBUG_MODE) {
          Serial.println("[Debug] RTC gating disabled. Use force_active / force_idle to drive the system.");
          // Safety: silence outputs when entering debug
          SystemManager::forceSystemState(SystemManager::IDLE);
          SystemManager::releaseOverride();  // allow controller-only commands to run freely
        } else {
          // Back to production: clear manual override so RTC gating resumes.
          SystemManager::releaseOverride();
          Serial.println("[Debug] RTC gating enabled. Manual override released.");
          // Immediately realign to the current RTC window.
          DateTime now = RtcScheduler::rtc.now();
          RtcScheduler::ActiveWindow w = RtcScheduler::getActiveWindow(now);
          if (RtcScheduler::isActiveWindow(w, now)) {
            SystemManager::forceSystemState(SystemManager::PRESYNC);
            SdStorage::log("System -> ACTIVE (debug off)", true);
            Serial.println("[Debug] realign: inside window -> ACTIVE (debug off)");
          } else {
            SystemManager::forceSystemState(SystemManager::IDLE);
            SdStorage::log("System -> IDLE (debug off)", true);
            Serial.println("[Debug] realign: outside window -> IDLE (debug off)");
          }
        }
      }
      else if (inputBuffer.startsWith("debug_light ")) {
        int val = inputBuffer.substring(12).toInt();
        DEBUG_MODE_LIGHT = (val != 0);
        Serial.print("[Debug] DEBUG_MODE_LIGHT = "); Serial.println(DEBUG_MODE_LIGHT);
      }
      else if (inputBuffer.startsWith("debug_speaker ")) {
        int val = inputBuffer.substring(14).toInt();
        DEBUG_MODE_SPEAKER = (val != 0);
        Serial.print("[Debug] DEBUG_MODE_SPEAKER = "); Serial.println(DEBUG_MODE_SPEAKER);
      }
      else if (inputBuffer.startsWith("debug_system ")) {
        int val = inputBuffer.substring(13).toInt();
        DEBUG_MODE_SYSTEM = (val != 0);
        Serial.print("[Debug] DEBUG_MODE_SYSTEM = "); Serial.println(DEBUG_MODE_SYSTEM);
      }
      else {
        Serial.print("[Unknown Command] ");
        Serial.println(inputBuffer);
      }

      inputBuffer = "";
    } else {
      inputBuffer += ch;
    }
  }
} 