#ifndef CONFIG_H
#define CONFIG_H

// ==================== Hardware Pin Configuration ====================

// --- SD Card Module ---
#define SD_CS_PIN 10  // Chip select pin for SD card

// --- DFPlayer Mini Module (Speaker) ---
#define DFPLAYER_RX           0   // RX pin to DFPlayer TX
#define DFPLAYER_TX           1   // TX pin to DFPlayer RX
#define DFPLAYER_BUSY_PIN     8   // DFPlayer BUSY pin (LOW when playing)

// --- Light System (AC Dimmer Module) ---
#define DIMMER_ZC_PIN         2   // Zero-cross detection input pin
#define DIMMER_PSM_PIN        3   // Phase control output pin (controls TRIAC pulse)

// ==================== Default System Behavior ====================
#define ACTIVE_START_HOUR       19
#define ACTIVE_START_MINUTE     30
#define ACTIVE_DURATION_HOUR    10
#define ACTIVE_DURATION_MINUTE  0

// Why not #define? 
// Because this allows us to refer to it in code while keeping it adjustable at runtime.
constexpr int DEFAULT_VOLUME = 18;   // Initial speaker volume level

#include "LightPattern.h"
#define TOTAL_TRACKS           TOTAL_PATTERNS

// ==================== Debug and Runtime Flags ====================
// Controls whether debugPrint() and debugPrintln() produce output
extern bool DEBUG_MODE;

// Component-specific debug flags
extern bool DEBUG_MODE_SYSTEM;
extern bool DEBUG_MODE_SPEAKER;
extern bool DEBUG_MODE_LIGHT;
extern bool DEBUG_MODE_RTC;

#endif