#pragma once

// #pragma once is a modern, cleaner way 
// to prevent a header file from being included multiple times during compilation.

#include <Arduino.h>
#include "Config.h"

/*
  A. Debug Printing
  Should the system emit verbose Serial logs for developers?

  B. Runtime Test Mode
  Is someone connected to Serial Monitor to test in-field?
*/

// ========== Debug Printing Macros ==========
#define debugPrint(x)   if (DEBUG_MODE) Serial.print(x)
#define debugPrintln(x) if (DEBUG_MODE) Serial.println(x)

// ========== Test Mode (runtime detection) ==========
inline bool isTestMode() {
  return Serial;  // Serial is active → someone is connected
}

// ========== Random Utility ==========
int getRandom(int min, int max, int exclude = -1);

// // ========== Shared State Transition Template ==========
// template<typename StateEnum>
// StateEnum enterState(StateEnum& current, StateEnum& prev, StateEnum next, const char* label = "") {
//     if (current != next) {
//         prev = current;
//         current = next;

//         Serial.print("[");
//         Serial.print(label);
//         Serial.print("] Entering state: ");
//         Serial.println(static_cast<int>(next));
//     }
//     return current;
// }