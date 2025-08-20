#pragma once

#include <Arduino.h> 
#include <DFRobotDFPlayerMini.h>

constexpr int DFPLAYER_RX = 0;
constexpr int DFPLAYER_TX = 1;
constexpr int DFPLAYER_BUSY_PIN = 8;
constexpr int DFPLAYER_SERIAL_BAUD = 9600;
constexpr int DEFAULT_VOLUME = 18;
constexpr int TOTAL_TRACKS = 25;

namespace Speaker {

    enum SpeakerState {
        IDLE,
        PLAYING,
        PAUSED,
        WAITING,
        UNKNOWN
    };

    extern int currentTrack;
    extern int targetPlayCount;
    extern int completedPlayCount;
    extern DFRobotDFPlayerMini player;
    extern SpeakerState currentState;

    void setDelayEnabled(bool enabled);

    bool init(Stream& serial);
    void enterState(SpeakerState newState); 

    int setTrack(int trackNumber);
    void setTargetPlayCount(int count);
    bool playTrack();
    void startPlayback();
    void startPlaybackWithTrack(int track, int targetPlayCount = 1);

    bool isPlaying();
    void pauseTrack();
    void resumeTrack();

    int selectNextTrack();
    int selectPrevTrack();

    int getRandom(int min, int max, int exclude = -1);

    void playbackShuffle(int playCount);
    void playbackSingleLoop(int playCount);
    void playbackSequence(int playCount);

    SpeakerState updateSpeakerState();
    const char* speakerStateToString(SpeakerState state);
}

