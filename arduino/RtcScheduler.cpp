// ================================================================
//  File: RtcScheduler.cpp
//  Role: Compute and query the ACTIVE time window using DS3231 RTC.
//
//  Responsibilities
//  ----------------
//  • Initialize the DS3231 and validate time at boot.
//  • Hold the in-memory schedule (start HH:MM, duration HH:MM).
//  • Provide helpers to compute today/yesterday active window and membership.
//
//  Timing & Reliability Notes
//  --------------------------
//  • RTC is polled at a coarse cadence by arduino.ino (e.g., 1 s); keep APIs fast.
//  • Avoid printing in hot paths; callers may be time-sensitive (e.g., dimmer).
//  • `getActiveWindow(now)` must be pure (no I/O) and deterministic.
//
//  Editing Guidelines
//  ------------------
//  • Keep all schedule state in this translation unit (anonymous namespace) to avoid
//    accidental external mutation. Use the provided setters to change it.
//  • Any added helpers should remain allocation-free and avoid blocking calls.
// ================================================================
#if DEBUG_MODE && DEBUG_MODE_RTC
  #define rtcPrint(x) debugPrint(x)
  #define rtcPrintln(x) debugPrintln(x)
#else
  #define rtcPrint(x)
  #define rtcPrintln(x)
#endif

#include "RtcScheduler.h"
#include "common_utils.h"

// Internal (file-scope) schedule configuration; not visible outside this file.
// Using an anonymous namespace gives internal linkage without introducing statics
// at global namespace scope.
namespace {
  // These hold the active window configuration
  int activeStartHour = ACTIVE_START_HOUR;
  int activeStartMinute = ACTIVE_START_MINUTE;
  int activeDurationHour = ACTIVE_DURATION_HOUR;
  int activeDurationMinute = ACTIVE_DURATION_MINUTE;
}

namespace RtcScheduler {

  RTC_DS3231 rtc;

  // Initialize RTC hardware and sanity-check time. On power loss or invalid clock,
  // we warn and leave scheduling to the operator (no silent auto-set here).
  void begin() {
    if (!rtc.begin()) {
      Serial.println("[RTC] Failed to initialize.");
      return;
    }

    DateTime now = rtc.now();

    if (rtc.lostPower() || now.year() < 2025) {
      Serial.println("[RTC] Lost power or invalid time. Manual reset required.");
      return;
    }

    Serial.print("[RTC] Current time: ");
    Serial.println(now.timestamp());
  }

  // Atomically update the in-memory schedule (HH:MM fields). See set*() for bounds.
  void setSchedule(int startH, int startM, int durH, int durM) {
    activeStartHour = startH;
    activeStartMinute = startM;
    activeDurationHour = durH;
    activeDurationMinute = durM;
  }

  // Individual setters clamp values to valid ranges to protect callers.
  void setStartHour(int h) { activeStartHour = constrain(h, 0, 23); }
  void setStartMinute(int m) { activeStartMinute = constrain(m, 0, 59); }
  void setDurationHour(int h) { activeDurationHour = constrain(h, 0, 23); }
  void setDurationMinute(int m) { activeDurationMinute = constrain(m, 0, 59); }

  int getStartHour() { return activeStartHour; }
  int getStartMinute() { return activeStartMinute; }
  int getDurationHour() { return activeDurationHour; }
  int getDurationMinute() { return activeDurationMinute; }

  // Overload: pure function that derives window from the current in-memory schedule.
  // Avoids I/O and is safe to call at a throttled cadence from the main loop.
  ActiveWindow getActiveWindow(DateTime now) {
    return getActiveWindow(now, activeStartHour, activeStartMinute, activeDurationHour, activeDurationMinute);
  }

  // Core window computation
  // -----------------------
  // Given `now` and an HH:MM start + HH:MM duration, compute the active window.
  // If `now` is before today's start, we consider "yesterday's" window to cover
  // spillover across midnight (e.g., 22:00–06:00). Otherwise, we use today's.
  ActiveWindow getActiveWindow(
    DateTime now,
    int startHour, int startMinute,
    int durationHour, int durationMinute
  ) {
    // Build a TimeSpan from HH:MM
    TimeSpan duration((durationHour * 3600L) + (durationMinute * 60L));
    // Candidate for today's window
    DateTime todayStart(now.year(), now.month(), now.day(), startHour, startMinute, 0);
    DateTime todayEnd = todayStart + duration;

    DateTime start;

    if (now >= todayStart) {
      start = todayStart;
    } else {
      // Early-morning spillover: we may still be inside yesterday's window.
      DateTime yesterday = now - TimeSpan(86400); // subtract one day
      DateTime yesterdayStart(yesterday.year(), yesterday.month(), yesterday.day(), startHour, startMinute, 0);
      DateTime yesterdayEnd = yesterdayStart + duration;

      if (now < yesterdayEnd) { // still inside yesterday's window
        start = yesterdayStart;
      } else {
        start = todayStart;
      }
    }

    // Final window
    DateTime end = start + duration;
    return { start, end };
  }

  // Membership test: inclusive at start, exclusive at end — matches typical
  // half-open interval semantics used by throttled polling in arduino.ino.
  bool isActiveWindow(const ActiveWindow& window, DateTime nowOverride) {
    return (nowOverride >= window.start && nowOverride < window.end);
  }
} // end namespace RtcScheduler