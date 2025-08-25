// ================================================================
//  File: SpeakerController.cpp
//  Role: DFPlayer Mini control + speaker playback FSM.
//
//  Responsibilities
//  ----------------
//  • Initialize and control the DFPlayer Mini (UART).
//  • Manage a simple state machine: IDLE → PLAYING → (WAITING) → IDLE.
//  • Provide manual controls (pause/resume/next/prev) and track selection.
//  • Coordinate with Light controller during tuning (restart light pattern).
//
//  Timing & Reliability Notes
//  --------------------------
//  • DFPlayer UART calls can block briefly; keep prints/logging throttled.
//  • The BUSY pin is polled to determine active playback (LOW = playing).
//  • Avoid heavy Serial/SD work inside hot paths to limit timing jitter.
//  • Debounce completion with MIN_PLAY_DURATION_MS to ignore spurious BUSY glitches.
//
//  Editing Guidelines
//  ------------------
//  • Keep the state machine transitions inside updateSpeakerState() explicit.
//  • Use startPlayback()/startPlaybackWithTrack() instead of playTrack() externally.
//  • When adding logs, throttle them; USB CDC may stall and affect timing.
// ================================================================
#define speakerPrint(x)   if (DEBUG_MODE && DEBUG_MODE_SPEAKER) debugPrint(x)
#define speakerPrintln(x) if (DEBUG_MODE && DEBUG_MODE_SPEAKER) debugPrintln(x)

#include "SpeakerController.h"
#include "common_utils.h"
#include "DelayPattern.h"
#include "LightController.h"
#include "SystemManager.h"

// === Speaker Controller Namespace ===
namespace Speaker {

  // Cached logical volume (0..30) mirrored to DFPlayer on setVolume().
  int currentVolume = DEFAULT_VOLUME;

  // Clamp and mirror to DFPlayer via UART; consider throttling callers if you add UI scrubbing.
  void setVolume(int vol) {
    currentVolume = constrain(vol, 0, 30);
    player.volume(currentVolume);
    speakerPrint("[Speaker] Volume set to ");
    speakerPrintln(currentVolume);
  }

  // Returns the cached logical volume; does not query DFPlayer.
  int getVolume() {
    return currentVolume;
  }

  // Whether to insert random delays between plays (production pattern control).
  static bool gDelayEnabled = true;  // default ON for production
  bool isDelayEnabled() { return gDelayEnabled; }
  void setDelayEnabled(bool enabled) { gDelayEnabled = enabled; }

  // WAITING state bookkeeping; used when delay patterns are enabled.
  unsigned long waitStartTime = 0;
  unsigned long waitDurationMillis = 0;
  int lastDelayIndex = -1;

  // Playback plan: current track number, target total plays, and completed count.
  int currentTrack = 1;
  int targetPlayCount = 1;
  int completedPlayCount = 0;

  // Hardware driver instance; must be initialized via init(Stream&).
  DFRobotDFPlayerMini player;
  
  SpeakerState currentState = IDLE;
  SpeakerState prevState = IDLE;

  // Debounce: we confirm BUSY transitioned to active once before counting a play,
  // and require a minimum play duration to avoid false end-detections.
  bool playbackStarted = false;

  unsigned long playbackStartMillis = 0;
  const unsigned long MIN_PLAY_DURATION_MS = 1000; // ignore completions shorter than this

  // Centralized transition helper: updates prev/current and emits throttled debug output.
  void enterState(SpeakerState& current, SpeakerState& prev, SpeakerState next) {
    if (current != next) {
        prev = current;
        current = next;
        speakerPrint("[Speaker] -> ");
        speakerPrintln(speakerStateToString(next));
    }
  }

  // Initialize DFPlayer transport + defaults; safe to call once at boot.
  bool init(Stream& serial) { 
    Serial1.begin(9600);              // Hardware UART to DFPlayer
    pinMode(DFPLAYER_BUSY_PIN, INPUT_PULLUP); // LOW = playing, per DFPlayer modules
    delay(200);                                   
    
    if (!player.begin(serial, true, false)) { // use provided Stream; disable feedback noise
        Serial.println("[Speaker] DFPlayer initialization failed.");
        Serial.print("Error type: "); Serial.println(player.readType());
        Serial.print("Error value: "); Serial.println(player.read());
        return false;
    }
    Serial.println("[Speaker] Init complete.");

    player.volume(DEFAULT_VOLUME);   // apply default volume to device
    enterState(currentState, prevState, IDLE);
    
    return true;
  }

  const char* speakerStateToString(SpeakerState state) {
      switch (state) {
          case IDLE: return "IDLE";
          case PLAYING: return "PLAYING";
          case WAITING: return "WAITING";
          case PAUSED: return "PAUSED";
          default: return "UNKNOWN";
      }
  }

  void resetState() {
    completedPlayCount = 0;
    enterState(currentState, prevState, IDLE);
  }

  // Update the logical current track; bounds-checked against TOTAL_TRACKS.
  int setTrack(int trackNumber) {
    if (trackNumber < 1 || trackNumber > TOTAL_TRACKS) {
        return false;
    }
    currentTrack = trackNumber;
    return currentTrack;
  }

  void setTargetPlayCount(int count) {
    targetPlayCount = max(count, 1);
    completedPlayCount = 0;
  }

  // NOTE: Controller-internal. External callers should use startPlayback()/startPlaybackWithTrack().
  // Directly calling playTrack() bypasses some state-machine bookkeeping.
  bool playTrack() {
    player.play(currentTrack);
    speakerPrint("[Speaker] Playing track ");
    speakerPrintln(currentTrack);
    // When tuning (DEBUG mode), restart the light fade so audio/visual stay aligned.
    if (DEBUG_MODE) {
      Light::startFadeIn();
    }
    return true;
  }

  // Preferred entry point: sets state and resets debounce markers.
  void startPlayback() {
    playTrack();
    playbackStarted = false;
    playbackStartMillis = millis();
    enterState(currentState, prevState, PLAYING);
  }

  // Convenience wrapper to set track and target count before starting.
  void startPlaybackWithTrack(int track, int targetPlayCount) {
    setTrack(track);
    setTargetPlayCount(targetPlayCount);
    startPlayback();
  }

  // DFPlayer BUSY pin: LOW = currently playing, HIGH = idle/ready.
  bool isPlaying() {
    return digitalRead(DFPLAYER_BUSY_PIN) == LOW;  // LOW means actively playing
  }

  // Guard against invalid transitions; DFPlayer commands are sent only when meaningful.
  void pauseTrack() {
    if (currentState == PLAYING) {
      player.pause();
      enterState(currentState, prevState, PAUSED);
    } else {
      speakerPrintln("[Speaker] Cannot pause — not playing.");
    }
  }

  void resumeTrack() {
  if (currentState == PAUSED) {
      player.start();
      enterState(currentState, prevState, PLAYING);
    } else {
      speakerPrintln("[Speaker] Cannot resume — not paused.");
    }
  }

  int selectNextTrack() {
    currentTrack++;
    if (currentTrack > TOTAL_TRACKS) currentTrack = 1;
    return currentTrack;
  }

  int selectPrevTrack() {
    currentTrack--;
    if (currentTrack < 1) currentTrack = TOTAL_TRACKS;
    return currentTrack;
  }

  // Tick the speaker FSM; returns the current state. Some branches return early to
  // avoid extra work within a single loop iteration (important for timing elsewhere).
  SpeakerState updateSpeakerState() {
    
    // if (currentState == prevState) return currentState;
    
    switch (currentState) {
  
      case IDLE:
        // No automatic action; waits for controller to explicitly call startPlayback()
        break;
      
      case PLAYING: {
        // Phase A: wait for BUSY to assert once so we know playback really started.
        if (!playbackStarted) {      
          if (isPlaying()) {
              // Serial.println("[Debug] Playback confirmed — isPlaying() = true");
              playbackStartMillis = millis();
              playbackStarted = true;  // Detect that playback has begun
              SystemManager::noteProgress();  // heartbeat: confirmed start
          } else {
              // Reset timer if not playing yet
              playbackStartMillis = millis();
          }
          return currentState;
        }         

        // Phase B: while BUSY is asserted, do minimal work; optionally print at 1 Hz.
        // Throttling prints avoids USB CDC stalls.
        if (isPlaying()) {
          static unsigned long lastStillMsg = 0;
          unsigned long now = millis();
          if (now - lastStillMsg > 1000) {  // Throttle ~1s
              speakerPrint("[Speaker] Still playing (track ");
              speakerPrint(currentTrack);
              speakerPrintln(")");
              lastStillMsg = now;
          }
          return currentState;
        }

        // Phase C: playback appears finished; verify it exceeded MIN_PLAY_DURATION_MS
        // to filter spurious BUSY glitches or very short spurts.
        if (millis() - playbackStartMillis < MIN_PLAY_DURATION_MS) {
          return currentState;  // Ignore premature false "IDLE"
        }

        // Playback finished
        speakerPrintln("[Speaker] Playback finished.");
        SystemManager::noteProgress();  // heartbeat: one play completed
        completedPlayCount++;

        // Decide whether to stop or loop/restart.
        if (completedPlayCount >= targetPlayCount) {
          enterState(currentState, prevState, IDLE);
        } else {
          playTrack();
          playbackStarted = false;
          enterState(currentState, prevState, PLAYING);
        }
        return currentState;
      } // end PLAYING

      // In C++ switch blocks:
          // If you don’t return from a case, you must use 'break;' to prevent fall-through into the next case.
          // But if you already return, control never reaches 'break;' anyway — the function ends right there.
      
      case WAITING:
        // Used when delay patterns are enabled between plays.
        if (millis() - waitStartTime < waitDurationMillis) {
            return currentState;  // Still waiting
        }
        if (completedPlayCount >= targetPlayCount) {
            enterState(currentState, prevState, IDLE);
        } else {
            playTrack();
            playbackStarted = false;
            enterState(currentState, prevState, PLAYING);
        }
        return currentState;

      case PAUSED:
        // No automatic action; waits for controller to explicitly call pauseTrack()
        break;
      default:
        Serial.println("[Warning] Unknown speaker state.");
        enterState(currentState, prevState, IDLE);
        break;
      }

      return currentState;
  }

  // Playback helpers — choose tracks according to a strategy.
  // Note: These set up a plan, then delegate to startPlaybackWithTrack().
  // The total play count refers to total plays, not "loop N times" exactly.
  void playbackShuffle(int playCount) {
    int next = getRandom(1, TOTAL_TRACKS, currentTrack);
    speakerPrint("[Speaker] Selected new track: ");
    speakerPrintln(next);
    startPlaybackWithTrack(next, playCount);
  }

  void playbackSingleLoop(int playCount) {
    startPlaybackWithTrack(currentTrack, playCount);
  }

  void playbackSequence(int playCount) {
    startPlaybackWithTrack(currentTrack, playCount);
    selectNextTrack(); 
  }
}

