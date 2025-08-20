#if DEBUG_MODE && DEBUG_MODE_RTC
  #define rtcPrint(x) debugPrint(x)
  #define rtcPrintln(x) debugPrintln(x)
#else
  #define rtcPrint(x)
  #define rtcPrintln(x)
#endif

#include "RtcScheduler.h"
#include "common_utils.h"

// This is a special kind of namespace in C++ called an unnamed namespace 
// (also called an anonymous namespace).
// It allows you to define variables or functions that are only visible within this file.

namespace {
  // These hold the active window configuration
  int activeStartHour = ACTIVE_START_HOUR;
  int activeStartMinute = ACTIVE_START_MINUTE;
  int activeDurationHour = ACTIVE_DURATION_HOUR;
  int activeDurationMinute = ACTIVE_DURATION_MINUTE;
}

namespace RtcScheduler {

  RTC_DS3231 rtc;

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

  void setSchedule(int startH, int startM, int durH, int durM) {
    activeStartHour = startH;
    activeStartMinute = startM;
    activeDurationHour = durH;
    activeDurationMinute = durM;
  }

  void setStartHour(int h) { activeStartHour = constrain(h, 0, 23); }
  void setStartMinute(int m) { activeStartMinute = constrain(m, 0, 59); }
  void setDurationHour(int h) { activeDurationHour = constrain(h, 0, 23); }
  void setDurationMinute(int m) { activeDurationMinute = constrain(m, 0, 59); }

  int getStartHour() { return activeStartHour; }
  int getStartMinute() { return activeStartMinute; }
  int getDurationHour() { return activeDurationHour; }
  int getDurationMinute() { return activeDurationMinute; }

  ActiveWindow getActiveWindow(DateTime now) {
    return getActiveWindow(now, activeStartHour, activeStartMinute, activeDurationHour, activeDurationMinute);
  }

  /*
  ”Two Functions with the Same Name” — Is this valid C++?
    Yes, this is legal and intentional use of function overloading in C++. 
    The compiler differentiates between them by their parameter signature:
	  •	The first takes 1 argument.
	  •	The second takes 5.
  */ 

  // Why are we doing this?
  // Because the first is a simplified wrapper for most use cases, 
  // and the second is a full version used internally or for advanced control.

  ActiveWindow getActiveWindow(
    DateTime now,
    int startHour, int startMinute,
    int durationHour, int durationMinute
  ) {
    TimeSpan duration((durationHour * 3600L) + (durationMinute * 60L));
    DateTime todayStart(now.year(), now.month(), now.day(), startHour, startMinute, 0);
    DateTime todayEnd = todayStart + duration;

    DateTime start;

    if (now >= todayStart) {
      start = todayStart;
    } else {
      // Special case: it’s morning (e.g., 2am), so maybe yesterday’s window is still open
      DateTime yesterday = now - TimeSpan(86400);
      DateTime yesterdayStart(yesterday.year(), yesterday.month(), yesterday.day(), startHour, startMinute, 0);
      DateTime yesterdayEnd = yesterdayStart + duration;

      if (now < yesterdayEnd) {
        start = yesterdayStart;
      } else {
        start = todayStart;
      }
    }

    DateTime end = start + duration;
    return { start, end };
  }

  bool isActiveWindow(const ActiveWindow& window, DateTime nowOverride) {
    return (nowOverride >= window.start && nowOverride < window.end);
  }
} // end namespace RtcScheduler