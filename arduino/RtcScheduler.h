#ifndef RTC_SCHEDULER_H
#define RTC_SCHEDULER_H

#include "Config.h"   
#include <RTClib.h>

namespace RtcScheduler {

  void setSchedule(int startHour, int startMinute, int durationHour, int durationMinute);
  
  int getStartHour();
  int getStartMinute();
  int getDurationHour();
  int getDurationMinute();

  void setStartHour(int h);
  void setStartMinute(int m);
  void setDurationHour(int h);
  void setDurationMinute(int m);

  struct ActiveWindow {
    DateTime start;
    DateTime end;
  };

  extern RTC_DS3231 rtc;

  void begin();

  // 1-arg wrapper: uses the current in-memory schedule set via setSchedule()/set*()
  ActiveWindow getActiveWindow(DateTime now = rtc.now());

  // Full form: explicit parameters (no defaults to prevent accidental use of compile-time constants)
  ActiveWindow getActiveWindow(
    DateTime now,
    int startHour,
    int startMinute,
    int durationHour,
    int durationMinute
  );

  bool isActiveWindow(const ActiveWindow& window, DateTime nowOverride = rtc.now());
}

#endif

/*
A namespace is not a class.
It doesn’t have public, private, or protected.
Anything you declare in a namespace (and not static or inside an anonymous namespace) has external linkage by default 
— meaning it’s visible to other translation units that #include the header.
*/