#ifndef SD_STORAGE_H
#define SD_STORAGE_H

#include <Arduino.h>

namespace SdStorage {
  bool begin();
  void log(const String& message, bool critical = false);
  void dumpLogs();
  void dumpConfig();
  void clearConfig();
  void clear();
  void saveConfigToSD();
  void loadConfigFromSD();
}

#endif // SD_STORAGE_H