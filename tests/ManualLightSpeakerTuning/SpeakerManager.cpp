#include "SpeakerManager.h"

namespace Speaker {

  bool delayEnabled = false;  // ← Set to false during manual tuning
  void setDelayEnabled(bool enabled) {
      delayEnabled = enabled;
  }

  constexpr int DELAYS[] = {
		  2100, 3100, 2000, 2500, 2600, 1800, 2400, 2100, 1900, 2100,
		  2700, 2900, 2000, 2000, 2200, 2300, 2500, 3300, 2800, 1700,
		  2800, 2100, 1500, 4000, 2900
		};
  constexpr int TOTAL_DELAYS = sizeof(DELAYS) / sizeof(DELAYS[0]);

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

  bool init(Stream& serial) {  
    pinMode(DFPLAYER_BUSY_PIN, INPUT); 
    delay(200);                                   
    
    if (!player.begin(serial, true, false)) {
        Serial.println("[Error] DFPlayer initialization failed.");
        return false;
    }
    Serial.println("[Speaker] Init complete.");

    player.volume(DEFAULT_VOLUME); 
    enterState(IDLE);
    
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

  void enterState(SpeakerState newState) {
      if (currentState != newState) {
          prevState = currentState;
          currentState = newState;

          Serial.print("[Speaker] Entering state: ");
          Serial.println(speakerStateToString(newState));
      }
  }

  void resetState() {
    completedPlayCount = 0;
    enterState(IDLE);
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
    return true;
  }

  // GOOD: Only use startPlayback() externally
  void startPlayback() {
    playTrack();
    playbackStarted = false;
    playbackStartMillis = millis();
    enterState(PLAYING);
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
    player.pause();
    enterState(PAUSED);
  }

  void resumeTrack() {
    player.start(); 
    enterState(PLAYING);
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
          } else {
              // Reset timer if not playing yet
              playbackStartMillis = millis();
          }
          return currentState;
        }         

        // Still playing — do nothing
        if (isPlaying()) {
            return currentState;
        }

        // Debounce: has it played long enough to be considered done?
        if (millis() - playbackStartMillis < MIN_PLAY_DURATION_MS) {
          return currentState;  // 👈 Ignore premature false "IDLE"
        }

        // Playback finished
        completedPlayCount++;

        // Delay is NOT enabled — skip delay and either end or continue
        if (!delayEnabled) {
            if (completedPlayCount >= targetPlayCount) {
                enterState(IDLE);
            } else {
                playTrack();
                playbackStarted = false;
            }
            return currentState;
        }

        // Delay is enabled — move to WAITING state
        int delayIndex = getRandom(0, TOTAL_DELAYS - 1, lastDelayIndex);
        Serial.print("[Speaker] Selected delay index: ");
        Serial.println(delayIndex);
        waitDurationMillis = DELAYS[delayIndex];
        waitStartTime = millis();
        lastDelayIndex = delayIndex;

        enterState(WAITING);
        return currentState;
      }

        // In C++ switch blocks:
	          // If you don’t return from a case, you must use 'break;' to prevent fall-through into the next case.
	          // But if you already return, control never reaches 'break;' anyway — the function ends right there.
      
      case WAITING:
        if (millis() - waitStartTime < waitDurationMillis) {
            return currentState;  // Still waiting
        }
        if (completedPlayCount >= targetPlayCount) {
            enterState(IDLE);
        } else {
            playTrack();
            playbackStarted = false;
            enterState(PLAYING);
        }
        return currentState;

      case PAUSED:
        // No automatic action; waits for controller to explicitly call pauseTrack()
        break;
      default:
        Serial.println("[Warning] Unknown speaker state.");
        enterState(IDLE);
        break;
      }

      return currentState;
  }

  // trackNum = getRandom(1, TOTAL_TRACKS, currentTrack);
  // delayTimeMs = getRandom(minDelayMs, maxDelayMs, currentDelayMs);

  // That = -1 makes the exclude parameter optional 
  // — classic C++ default argument syntax.
  int getRandom(int min, int max, int exclude) {
    if (min > max) {
        int temp = min;
        min = max;
        max = temp;
    }

    if (min == max) return min;

    int result;
    do {
        result = random(min, max + 1);  // inclusive upper bound
    } while (result == exclude);

    return result;
  }

  // Set a total number of playback attempts (or clip plays), 
  // not necessarily repeats of the same track.
  void playbackShuffle(int playCount) {
    int next = getRandom(1, TOTAL_TRACKS, currentTrack);
    Serial.print("[Speaker] Selected new track: ");
    Serial.println(next);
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

