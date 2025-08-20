#define speakerPrint(x)   if (DEBUG_MODE && DEBUG_MODE_SPEAKER) debugPrint(x)
#define speakerPrintln(x) if (DEBUG_MODE && DEBUG_MODE_SPEAKER) debugPrintln(x)

#include "SpeakerController.h"
#include "common_utils.h"
#include "DelayPattern.h"
#include "LightController.h"
#include "SystemManager.h"

namespace Speaker {

  int currentVolume = DEFAULT_VOLUME;

  void setVolume(int vol) {
    currentVolume = constrain(vol, 0, 30);
    player.volume(currentVolume);
    speakerPrint("[Speaker] Volume set to ");
    speakerPrintln(currentVolume);
  }

  int getVolume() {
    return currentVolume;
  }

  static bool gDelayEnabled = true;  // default ON for production
  bool isDelayEnabled() { return gDelayEnabled; }
  void setDelayEnabled(bool enabled) { gDelayEnabled = enabled; }

  unsigned long waitStartTime = 0;
  unsigned long waitDurationMillis = 0;
  int lastDelayIndex = -1;

  int currentTrack = 1;
  int targetPlayCount = 1;
  int completedPlayCount = 0;

  DFRobotDFPlayerMini player;
  
  SpeakerState currentState = IDLE;
  SpeakerState prevState = IDLE;

  bool playbackStarted = false;

  unsigned long playbackStartMillis = 0;
  const unsigned long MIN_PLAY_DURATION_MS = 1000; 

  void enterState(SpeakerState& current, SpeakerState& prev, SpeakerState next) {
    if (current != next) {
        prev = current;
        current = next;
        speakerPrint("[Speaker] -> ");
        speakerPrintln(speakerStateToString(next));
    }
  }

  bool init(Stream& serial) { 
    Serial1.begin(9600);
    pinMode(DFPLAYER_BUSY_PIN, INPUT_PULLUP); 
    delay(200);                                   
    
    if (!player.begin(serial, true, false)) {
        Serial.println("[Speaker] DFPlayer initialization failed.");
        Serial.print("Error type: "); Serial.println(player.readType());
        Serial.print("Error value: "); Serial.println(player.read());
        return false;
    }
    Serial.println("[Speaker] Init complete.");

    player.volume(DEFAULT_VOLUME); 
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

  // BAD: Directly calling playTrack() from controller logic
  bool playTrack() {
    player.play(currentTrack);
    speakerPrint("[Speaker] Playing track ");
    speakerPrintln(currentTrack);
    // When tuning (DEBUG mode), restart light pattern on each track start
    if (DEBUG_MODE) {
      Light::startFadeIn();
    }
    return true;
  }

  // GOOD: Only use startPlayback() externally
  void startPlayback() {
    playTrack();
    playbackStarted = false;
    playbackStartMillis = millis();
    enterState(currentState, prevState, PLAYING);
  }

  void startPlaybackWithTrack(int track, int targetPlayCount) {
    setTrack(track);
    setTargetPlayCount(targetPlayCount);
    startPlayback();
  }

  bool isPlaying() {
    return digitalRead(DFPLAYER_BUSY_PIN) == LOW;  // LOW means actively playing
  }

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

  SpeakerState updateSpeakerState() {
    
    // if (currentState == prevState) return currentState;
    
    switch (currentState) {
  
      case IDLE:
        // No automatic action; waits for controller to explicitly call startPlayback()
        break;
      
      case PLAYING: {
        // Wait until playback has truly started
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

        // Still playing — do nothing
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

        // Debounce: has it played long enough to be considered done?
        if (millis() - playbackStartMillis < MIN_PLAY_DURATION_MS) {
          return currentState;  // Ignore premature false "IDLE"
        }

        // Playback finished
        speakerPrintln("[Speaker] Playback finished.");
        SystemManager::noteProgress();  // heartbeat: one play completed
        completedPlayCount++;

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

  // Set a total number of playback attempts (or clip plays), 
  // not necessarily repeats of the same track.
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

