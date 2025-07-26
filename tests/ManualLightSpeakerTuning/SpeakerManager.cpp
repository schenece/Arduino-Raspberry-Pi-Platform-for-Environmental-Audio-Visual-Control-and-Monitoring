#include "SpeakerManager.h"

namespace Speaker {
  int currentTrack = 1;
  int targetPlayCount = 1;
  int completedPlayCount = 0;

  DFRobotDFPlayerMini player;
  
  SpeakerState currentState = IDLE;
  SpeakerState prevState = IDLE;

  bool playbackStarted = false;

  bool init(Stream& serial) {  
    pinMode(DFPLAYER_BUSY_PIN, INPUT); 
    delay(200);                                   
    
    if (!player.begin(serial, true, true)) {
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
    enterState(PAUSED);;
  }

  void resumeTrack() {
    player.start(); 
    enterState(PLAYING);;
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
      case PLAYING:
        if (!playbackStarted) {        // Wait until playback has truly started
          if (isPlaying()) {
              playbackStarted = true;  // Detect that playback has begun
          }
          return currentState;
        }         

        if (isPlaying()) {
            return currentState;       // STILL playing — do nothing
        }

        // Playback finished
        completedPlayCount++;
        if (completedPlayCount >= targetPlayCount) {
            enterState(IDLE);
        } else {
            playTrack();
            playbackStarted = false;
        }
        break;
      case PAUSED:
        // No automatic action; waits for controller to explicitly call pauseTrack()
        break;
      default:
        Serial.println("[Warning] Unknown speaker state.");
        enterState(IDLE);;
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

